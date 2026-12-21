#include "SceneLog.h"

#include <chrono>
#include <cstddef>
#include <format>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Net.h"

// CommonLib only declares these; the layouts are Skyrim Together's (Code/client/Games/Skyrim/Events/EventDispatcher.h),
// which it reads in the same game version.
namespace RE
{
    struct TESSceneEvent
    {
        void*         callback;  // 00
        std::uint32_t sceneId;   // 08
        std::uint32_t type;      // 0C: 0 = begin, else end
    };
    static_assert(offsetof(TESSceneEvent, type) == 0xC);

    struct TESScenePhaseEvent
    {
        void*         callback;    // 00
        std::uint32_t sceneId;     // 08
        std::uint32_t phaseIndex;  // 0C: from 0, like the fragment records (tools/esm_fragments.py)
        std::uint32_t type;        // 10: 0 = begin, else end
    };
    static_assert(offsetof(TESScenePhaseEvent, type) == 0x10);
}

namespace EAT::SceneLog
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        // After the last scene with the player ends, stage fragments and the scene's own end fragment still run (fades,
        // EnablePlayerControls after a Wait). What is still taken from the player after this long, they left behind.
        constexpr auto kLeftoverDelay = std::chrono::seconds(8);

        std::mutex          g_lock;
        clock::time_point   g_checkAt{};  // zero: no check pending
        RE::FormID                     g_lastScene = 0;  // the last scene that had the player
        RE::FormID                     g_polledScene = 0;  // main thread: the player's scene at the last Tick
        std::unordered_set<RE::FormID> g_playerScenes;   // scenes that began with the player and haven't ended

        // Each playing scene's phase and since when. One that runs this long gets its actors logged once: a scene
        // waiting on an actor (MQ06's Calia in the 2026-12-21 playtests) otherwise leaves nothing in the log.
        constexpr auto kStallDelay = std::chrono::seconds(15);
        struct OpenPhase
        {
            std::uint32_t     phase;
            clock::time_point since;
            bool              logged;
        };
        std::unordered_map<RE::FormID, OpenPhase> g_phases;
        clock::time_point                          g_nextStallCheck{};


        const char* Role()
        {
            if (!Net::HasPeersSnapshot())
                return "solo";
            return Net::IsReferenceSnapshot() ? "leader" : "member";
        }

        bool HasPlayer(const RE::BGSScene* a_scene)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            return player && a_scene && player->GetCurrentScene() == a_scene;
        }

        std::string Quest(const RE::BGSScene* a_scene)
        {
            const auto quest = a_scene ? a_scene->parentQuest : nullptr;
            if (!quest)
                return "no quest";
            return std::format("quest {:X} stage {}", quest->GetFormID(), quest->GetCurrentStageID());
        }

        // The scene's actors as they are now: package, AI, where, how far from the player.
        void LogStall(RE::FormID a_sceneId, std::uint32_t a_phase, long long a_seconds)
        {
            const auto scene = RE::TESForm::LookupByID<RE::BGSScene>(a_sceneId);
            const auto quest = scene ? scene->parentQuest : nullptr;
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!scene || !quest || !player)
                return;
            const auto playerPos = player->GetPosition();
            SKSE::log::warn("scene {:X} phase {} still running after {} s ({}, {}); player at ({:.0f}, {:.0f}, {:.0f}){}", a_sceneId, a_phase, a_seconds,
                            Quest(scene), Role(), playerPos.x, playerPos.y, playerPos.z, HasPlayer(scene) ? ", in the scene" : "");
            for (const auto aliasId : scene->actors) {
                const auto ref = quest->GetAliasedRef(aliasId).get();
                const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                if (!actor) {
                    SKSE::log::warn("  alias {}: no actor", aliasId);
                    continue;
                }
                const auto pos = actor->GetPosition();
                const auto package = actor->GetCurrentPackage();
                const auto scenePlaying = actor->GetCurrentScene();
                SKSE::log::warn("  alias {}: {}({:X}) package {:X}, AI {}, 3D {}, in scene {:X}, at ({:.0f}, {:.0f}, {:.0f}), {:.0f} from the player", aliasId,
                                actor->GetDisplayFullName(), actor->GetFormID(), package ? package->GetFormID() : 0, actor->IsAIEnabled() ? "on" : "off",
                                actor->Is3DLoaded() ? "loaded" : "not loaded", scenePlaying ? scenePlaying->GetFormID() : 0, pos.x, pos.y, pos.z,
                                pos.GetDistance(playerPos));
            }
        }

        // What is taken from the player, or empty when nothing is.
        std::string Locks()
        {
            std::string out;
            const auto  add = [&out](std::string_view a_what) {
                if (!out.empty())
                    out += ", ";
                out += a_what;
            };
            if (const auto controls = RE::ControlMap::GetSingleton()) {
                if (!controls->IsMovementControlsEnabled())
                    add("movement off");
                if (!controls->IsActivateControlsEnabled())
                    add("activation off");
                if (!controls->IsLookingControlsEnabled())
                    add("looking off");
                if (!controls->IsMenuControlsEnabled())
                    add("menus off");
                if (!controls->IsFightingControlsEnabled())
                    add("fighting off");
            }
            if (const auto player = RE::PlayerCharacter::GetSingleton()) {
                if (const float alpha = player->GetAlpha(); alpha < 0.99f)
                    add(std::format("alpha {:.2f}", alpha));
                if (player->IsGhost())
                    add("ghost");
            }
            return out;
        }

        class SceneSink : public RE::BSTEventSink<RE::TESSceneEvent>
        {
        public:
            static SceneSink* Get()
            {
                static SceneSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSceneEvent* a_event, RE::BSTEventSource<RE::TESSceneEvent>*) override
            {
                if (!a_event)
                    return RE::BSEventNotifyControl::kContinue;
                const auto scene = RE::TESForm::LookupByID<RE::BGSScene>(a_event->sceneId);
                const bool begin = a_event->type == 0;
                // At the end the player may already be out of the scene: remember who began with the player instead.
                bool        withPlayer = false;
                std::string locks;
                {
                    std::scoped_lock l(g_lock);
                    if (begin) {
                        withPlayer = HasPlayer(scene);
                        if (withPlayer) {
                            g_playerScenes.insert(a_event->sceneId);
                            g_lastScene = a_event->sceneId;
                            g_checkAt = {};
                        }
                    } else {
                        g_phases.erase(a_event->sceneId);
                        withPlayer = g_playerScenes.erase(a_event->sceneId) > 0;
                        if (withPlayer && g_playerScenes.empty())
                            g_checkAt = clock::now() + kLeftoverDelay;
                        locks = Locks();
                    }
                }
                if (begin)
                    SKSE::log::info("scene {:X} begins ({}, {}{})", a_event->sceneId, Quest(scene), Role(), withPlayer ? ", with the player" : "");
                else
                    SKSE::log::info("scene {:X} ends ({}, {}{}){}", a_event->sceneId, Quest(scene), Role(), withPlayer ? ", with the player" : "",
                                    locks.empty() ? "" : "; player: " + locks);
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class PhaseSink : public RE::BSTEventSink<RE::TESScenePhaseEvent>
        {
        public:
            static PhaseSink* Get()
            {
                static PhaseSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESScenePhaseEvent* a_event, RE::BSTEventSource<RE::TESScenePhaseEvent>*) override
            {
                if (!a_event)
                    return RE::BSEventNotifyControl::kContinue;
                SKSE::log::info("scene {:X} phase {} {}", a_event->sceneId, a_event->phaseIndex, a_event->type == 0 ? "begins" : "ends");
                std::scoped_lock l(g_lock);
                if (a_event->type == 0)
                    g_phases[a_event->sceneId] = {a_event->phaseIndex, clock::now(), false};
                else if (const auto it = g_phases.find(a_event->sceneId); it != g_phases.end() && it->second.phase == a_event->phaseIndex)
                    g_phases.erase(it);
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class StageSink : public RE::BSTEventSink<RE::TESQuestStageEvent>
        {
        public:
            static StageSink* Get()
            {
                static StageSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESQuestStageEvent* a_event, RE::BSTEventSource<RE::TESQuestStageEvent>*) override
            {
                if (a_event)
                    SKSE::log::info("quest {:X} stage {} ({})", a_event->formID, a_event->stage, Role());
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        const auto events = RE::ScriptEventSourceHolder::GetSingleton();
        if (!events)
            return;
        events->AddEventSink<RE::TESSceneEvent>(SceneSink::Get());
        events->AddEventSink<RE::TESScenePhaseEvent>(PhaseSink::Get());
        events->AddEventSink<RE::TESQuestStageEvent>(StageSink::Get());
    }

    void Tick()
    {
        // The player's own scene, asked every tick: doesn't depend on when the game puts the player into a scene
        // relative to its begin event.
        if (const auto player = RE::PlayerCharacter::GetSingleton()) {
            const auto current = player->GetCurrentScene();
            const auto id = current ? current->GetFormID() : 0;
            if (id != g_polledScene) {
                std::scoped_lock l(g_lock);
                if (id) {
                    g_lastScene = id;
                    g_checkAt = {};
                } else if (g_playerScenes.empty()) {
                    g_checkAt = clock::now() + kLeftoverDelay;
                }
                g_polledScene = id;
            }
        }
        if (const auto now = clock::now(); now >= g_nextStallCheck) {
            g_nextStallCheck = now + std::chrono::seconds(1);
            std::vector<std::pair<RE::FormID, OpenPhase>> stalled;
            {
                std::scoped_lock l(g_lock);
                for (auto& [id, open] : g_phases) {
                    if (!open.logged && now - open.since >= kStallDelay) {
                        open.logged = true;
                        stalled.emplace_back(id, open);
                    }
                }
            }
            for (const auto& [id, open] : stalled)
                LogStall(id, open.phase, std::chrono::duration_cast<std::chrono::seconds>(now - open.since).count());
        }

        RE::FormID scene = 0;
        {
            std::scoped_lock l(g_lock);
            if (g_checkAt == clock::time_point{} || clock::now() < g_checkAt)
                return;
            g_checkAt = {};
            scene = g_lastScene;
        }
        if (const auto locks = Locks(); !locks.empty())
            SKSE::log::warn("player still has {} {}s after the last scene with them ended (scene {:X}, {})", locks,
                            std::chrono::duration_cast<std::chrono::seconds>(kLeftoverDelay).count(), scene, Role());
    }

    void OnGameUnloaded()
    {
        std::scoped_lock l(g_lock);
        g_checkAt = {};
        g_lastScene = 0;
        g_polledScene = 0;
        g_playerScenes.clear();
        g_phases.clear();
    }
}
