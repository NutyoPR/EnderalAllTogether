#include "NpcLog.h"

#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "Forms.h"
#include "LogLimit.h"
#include "Net.h"

namespace EAT::NpcLog
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        // Reading the skeleton costs more than the rest, and a fall lasts longer than this.
        constexpr auto kPosePeriod = std::chrono::milliseconds(200);

        // Pelvis over the feet and head over the pelvis, as Skyrim Together tells a lying body from a standing one.
        constexpr float kStandingHeight = 50.0f;
        constexpr float kUprightTorso = 35.0f;

        struct State
        {
            RE::ACTOR_LIFE_STATE life{};
            RE::KNOCK_STATE_ENUM knock{};
            RE::FormID           race = 0;
            RE::FormID           left = 0;
            RE::FormID           right = 0;
            bool                 essential = false;
            bool                 isProtected = false;
            bool                 lying = false;

            bool operator==(const State&) const = default;
        };

        // Main thread.
        std::unordered_map<RE::FormID, State> g_states;
        clock::time_point                     g_nextPose{};
        LogLimit                              g_limit{ "npc", 30 };

        const char* Role()
        {
            if (!Net::HasPeersSnapshot())
                return "solo";
            return Net::IsReferenceSnapshot() ? "leader" : "member";
        }

        std::string Life(RE::ACTOR_LIFE_STATE a_state)
        {
            switch (a_state) {
            case RE::ACTOR_LIFE_STATE::kAlive:
                return "alive";
            case RE::ACTOR_LIFE_STATE::kDying:
                return "dying";
            case RE::ACTOR_LIFE_STATE::kDead:
                return "dead";
            case RE::ACTOR_LIFE_STATE::kEssentialDown:
                return "down";
            case RE::ACTOR_LIFE_STATE::kBleedout:
                return "bleedout";
            default:
                return std::format("life state {}", static_cast<std::uint32_t>(a_state));
            }
        }

        bool IsAlive(RE::ACTOR_LIFE_STATE a_state)
        {
            return a_state != RE::ACTOR_LIFE_STATE::kDying && a_state != RE::ACTOR_LIFE_STATE::kDead;
        }

        // Empty for a body without these bones (animals) or without 3D.
        std::optional<bool> IsLying(RE::Actor* a_actor)
        {
            static const RE::BSFixedString kPelvis{ "NPC Pelvis [Pelv]" };
            static const RE::BSFixedString kHead{ "NPC Head [Head]" };
            const auto                     root = a_actor->Get3D(false);
            const auto                     pelvis = root ? root->GetObjectByName(kPelvis) : nullptr;
            const auto                     head = root ? root->GetObjectByName(kHead) : nullptr;
            if (!pelvis || !head)
                return std::nullopt;
            return pelvis->world.translate.z - a_actor->GetPositionZ() < kStandingHeight &&
                head->world.translate.z - pelvis->world.translate.z < kUprightTorso;
        }

        State Read(RE::Actor* a_actor, const State* a_last, bool a_pose)
        {
            State      state;
            const auto actorState = a_actor->AsActorState();
            state.life = actorState->GetLifeState();
            state.knock = actorState->GetKnockState();
            const auto race = a_actor->GetRace();
            state.race = race ? race->GetFormID() : 0;
            const auto& flags = a_actor->GetActorRuntimeData().boolFlags;
            state.essential = flags.any(RE::Actor::BOOL_FLAGS::kEssential);
            state.isProtected = flags.any(RE::Actor::BOOL_FLAGS::kProtected);
            if (!IsOtherPlayer(a_actor)) {  // players switch weapons all the time
                const auto left = a_actor->GetEquippedObject(true);
                const auto right = a_actor->GetEquippedObject(false);
                state.left = left ? left->GetFormID() : 0;
                state.right = right ? right->GetFormID() : 0;
            }
            state.lying = a_last && a_last->lying;
            // The dead lie, and so do sleepers.
            if (!IsAlive(state.life) || actorState->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal)
                state.lying = false;
            else if (a_pose)
                state.lying = IsLying(a_actor).value_or(false);
            return state;
        }

        std::string Changes(const State& a_old, const State& a_new)
        {
            std::string out;
            const auto  add = [&out](const std::string& a_what) {
                if (!out.empty())
                    out += ", ";
                out += a_what;
            };
            if (a_old.life != a_new.life)
                add(std::format("{} -> {}", Life(a_old.life), Life(a_new.life)));
            if (a_old.knock != a_new.knock)
                add(std::format("knock state {} -> {}", static_cast<std::uint32_t>(a_old.knock), static_cast<std::uint32_t>(a_new.knock)));
            if (a_old.lying != a_new.lying && IsAlive(a_new.life))
                add(a_new.lying ? "lies on the ground" : "off the ground");
            if (a_old.race != a_new.race)
                add(std::format("race {:X} -> {:X}", a_old.race, a_new.race));
            if (a_old.left != a_new.left)
                add(std::format("left hand {:X} -> {:X}", a_old.left, a_new.left));
            if (a_old.right != a_new.right)
                add(std::format("right hand {:X} -> {:X}", a_old.right, a_new.right));
            if (a_old.essential != a_new.essential)
                add(a_new.essential ? "now essential" : "no longer essential");
            if (a_old.isProtected != a_new.isProtected)
                add(a_new.isProtected ? "now protected" : "no longer protected");
            return out;
        }

        std::string Name(RE::Actor* a_actor)
        {
            const auto name = a_actor->GetDisplayFullName();
            return std::format("{:X} {}", a_actor->GetFormID(), name && *name ? name : "(no name)");
        }

        // ---- Papyrus (EnderalAllTogether.psc) ----
        void LogLine(RE::StaticFunctionTag*, RE::BSFixedString a_line)
        {
            SKSE::log::info("script ({}): {}", Role(), a_line.c_str());
        }

        void LogNpc(RE::StaticFunctionTag*, RE::Actor* a_actor, RE::BSFixedString a_line)
        {
            SKSE::log::info("script ({}): npc {}: {}", Role(), a_actor ? Name(a_actor) : "none", a_line.c_str());
        }
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        a_vm->RegisterFunction("LogLine", "EnderalAllTogether", LogLine, true);
        a_vm->RegisterFunction("LogNpc", "EnderalAllTogether", LogNpc, true);
        return true;
    }

    void Tick()
    {
        const auto lists = RE::ProcessLists::GetSingleton();
        if (!lists)
            return;
        const auto now = clock::now();
        const bool pose = now >= g_nextPose;
        if (pose)
            g_nextPose = now + kPosePeriod;

        std::unordered_set<RE::FormID> seen;
        lists->ForEachHighActor([&](RE::Actor* a_actor) {
            if (!a_actor || a_actor->IsPlayerRef() || !a_actor->AsActorState())
                return RE::BSContainer::ForEachResult::kContinue;
            const auto  id = a_actor->GetFormID();
            const auto  it = g_states.find(id);
            const auto  last = it != g_states.end() ? &it->second : nullptr;
            const State state = Read(a_actor, last, pose);
            if (pose)
                seen.insert(id);
            if (last && *last == state)
                return RE::BSContainer::ForEachResult::kContinue;
            if (last && g_limit.Allow(id)) {
                const auto pos = a_actor->GetPosition();
                const auto values = a_actor->AsActorValueOwner();
                SKSE::log::info("npc {} ({}): {}; health {:.0f}, at ({:.0f}, {:.0f}, {:.0f})", Name(a_actor), Role(), Changes(*last, state),
                    values ? values->GetActorValue(RE::ActorValue::kHealth) : 0.0f, pos.x, pos.y, pos.z);
            }
            g_states.insert_or_assign(id, state);
            return RE::BSContainer::ForEachResult::kContinue;
        });
        if (pose) {
            // An unloaded NPC keeps its last state, so what changed meanwhile is written once it's back. Not a temporary
            // one: its ID goes to another NPC.
            std::erase_if(g_states, [&seen](const auto& a_entry) { return IsTemporary(a_entry.first) && !seen.contains(a_entry.first); });
            g_limit.Flush();
        }
    }

    void OnGameUnloaded()
    {
        g_states.clear();
    }
}
