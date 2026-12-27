#include "SceneLog.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "LogLimit.h"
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

    struct TESSceneActionEvent
    {
        void*         callback;     // 00
        std::uint32_t sceneId;      // 08
        std::uint32_t actionIndex;  // 0C
        std::uint32_t questId;      // 10
        std::uint32_t aliasId;      // 14
    };
    static_assert(offsetof(TESSceneActionEvent, aliasId) == 0x14);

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

        // How long a phase runs before what its NPCs are doing is written down, and again.
        constexpr std::array kStalledAfter{ std::chrono::seconds(5), std::chrono::seconds(15), std::chrono::seconds(30), std::chrono::seconds(60), std::chrono::seconds(180) };

        struct RunningPhase
        {
            std::uint32_t     index;
            clock::time_point since;
            std::size_t       reports = 0;
        };

        std::mutex                                   g_lock;
        clock::time_point                            g_checkAt{};  // zero: no check pending
        RE::FormID                                   g_lastScene = 0;  // the last scene that had the player
        RE::FormID                                   g_polledScene = 0;  // main thread: the player's scene at the last Tick
        std::unordered_set<RE::FormID>               g_playerScenes;   // scenes that began with the player and haven't ended
        std::unordered_map<RE::FormID, RunningPhase> g_phases;  // by scene
        LogLimit                                     g_sceneLimit{ "scene", 60 };
        LogLimit                                     g_questLimit{ "quest", 40 };
        std::string                                  g_loggedLocks;     // main thread
        RE::FormID                                   g_loggedPlace = 0;  // main thread: the player's interior or worldspace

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
                if (player->GetAlpha() < 0.99f)
                    add("see-through");
                if (player->IsGhost())
                    add("ghost");
            }
            return out;
        }

        // What an NPC is doing: whether it runs the scene's package, sits or leans on something, or can't move.
        std::string Doing(RE::Actor* a_actor)
        {
            const auto package = a_actor->GetCurrentPackage();
            const auto furniture = a_actor->GetOccupiedFurniture().get();
            const auto scene = a_actor->GetCurrentScene();
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto pos = a_actor->GetPosition();
            bool       inFurniture = false;  // the animation graph's own idea, which can differ from the AI's
            a_actor->GetGraphVariableBool("isInFurniture", inFurniture);
            return std::format("package {:X}, scene {:X}, sit state {}, furniture {:X}, {}{}{}{}{}at ({:.0f}, {:.0f}, {:.0f}), {:.0f} from the player",
                package ? package->GetFormID() : 0, scene ? scene->GetFormID() : 0, std::to_underlying(a_actor->AsActorState()->GetSitSleepState()),
                furniture ? furniture->GetFormID() : 0, inFurniture ? "animated in furniture, " : "", a_actor->Is3DLoaded() ? "" : "no 3D, ", a_actor->IsAIEnabled() ? "" : "AI off, ",
                a_actor->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kMovementBlocked) ? "movement blocked, " : "",
                a_actor->IsMoving() ? "moving, " : "", pos.x, pos.y, pos.z, player ? pos.GetDistance(player->GetPosition()) : -1.0f);
        }

        // Scenes that restart nonstop are cut short, never one with the player in it.
        bool Allowed(RE::FormID a_scene)
        {
            {
                std::scoped_lock l(g_lock);
                if (g_playerScenes.contains(a_scene) || a_scene == g_polledScene)
                    return true;
            }
            return g_sceneLimit.Allow(a_scene);
        }

        std::string Describe(const RE::BGSScene* a_scene, RE::BGSSceneAction* a_action)
        {
            constexpr std::array kTypes{ "dialogue", "package", "timer" };
            const auto           type = std::to_underlying(a_action->GetType());
            const auto           ref = a_scene->parentQuest ? a_scene->parentQuest->GetAliasedRef(a_action->actorID).get() : nullptr;
            return std::format("{} {} of alias {} ({:X})", type >= 0 && static_cast<std::size_t>(type) < kTypes.size() ? kTypes[type] : "action",
                a_action->index, a_action->actorID, ref ? ref->GetFormID() : 0);
        }

        // The actions of a phase that aren't complete: what it is waiting for, when it has no conditions of its own.
        std::string Unfinished(const RE::BGSScene* a_scene, std::uint32_t a_phase)
        {
            constexpr std::uint8_t kComplete = 1 << 1;  // Skyrim Together's BGSSceneAction::IsComplete
            std::string            out;
            for (const auto action : a_scene->actions) {
                if (!action || a_phase < action->startPhase || a_phase > action->endPhase || (action->unk14 & kComplete))
                    continue;
                if (!out.empty())
                    out += ", ";
                out += Describe(a_scene, action);
            }
            return out.empty() ? "none" : out;
        }

        // Main thread, just after a scene ended with a phase still running: who may have ended it.
        void ReportCutShort(RE::FormID a_scene, std::uint32_t a_phase)
        {
            const auto scene = RE::TESForm::LookupByID<RE::BGSScene>(a_scene);
            if (!scene || !scene->parentQuest)
                return;
            std::string who;
            for (const auto alias : scene->actors) {
                const auto ref = scene->parentQuest->GetAliasedRef(alias).get();
                const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                if (!actor)
                    continue;
                if (actor->IsDead())
                    who += std::format(", {:X} dead", actor->GetFormID());
                else if (actor->IsInCombat())
                    who += std::format(", {:X} in combat", actor->GetFormID());
                if (actor->IsDisabled())
                    who += std::format(", {:X} disabled", actor->GetFormID());
            }
            SKSE::log::info("scene {:X} ended during phase {} of 0-{} ({}){}", a_scene, a_phase, scene->phases.empty() ? 0 : scene->phases.size() - 1, Role(), who);
        }

        // Main thread: what cutscenes take from the player and give back, and where the player goes.
        void ReportPlayer()
        {
            if (auto locks = Locks(); locks != g_loggedLocks) {
                SKSE::log::info("player: {} (was: {}; {})", locks.empty() ? "nothing locked" : locks, g_loggedLocks.empty() ? "nothing locked" : g_loggedLocks, Role());
                g_loggedLocks = std::move(locks);
            }
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto cell = player ? player->GetParentCell() : nullptr;
            if (!cell)
                return;
            const auto         world = cell->IsInteriorCell() ? nullptr : player->GetWorldspace();
            const RE::TESForm* place = world ? static_cast<const RE::TESForm*>(world) : cell;
            if (place->GetFormID() != g_loggedPlace) {
                g_loggedPlace = place->GetFormID();
                const auto pos = player->GetPosition();
                SKSE::log::info("player is in {} {:X} now, at ({:.0f}, {:.0f}, {:.0f})", world ? "worldspace" : "interior", g_loggedPlace, pos.x, pos.y, pos.z);
            }
        }

        // Main thread.
        void ReportStalledPhases()
        {
            std::vector<std::pair<RE::FormID, RunningPhase>> stalled;
            {
                std::scoped_lock l(g_lock);
                const auto       now = clock::now();
                for (auto& [id, phase] : g_phases) {
                    if (phase.reports < kStalledAfter.size() && now - phase.since >= kStalledAfter[phase.reports]) {
                        stalled.emplace_back(id, phase);
                        ++phase.reports;
                    }
                }
            }
            for (const auto& [id, phase] : stalled) {
                const auto scene = RE::TESForm::LookupByID<RE::BGSScene>(id);
                if (!scene || !scene->isPlaying || !scene->parentQuest)
                    continue;
                if (!Allowed(id))
                    continue;
                SKSE::log::info("scene {:X} still in phase {} after {}s ({}): unfinished: {}", id, phase.index, kStalledAfter[phase.reports].count(),
                    Role(), Unfinished(scene, phase.index));
                for (const auto alias : scene->actors) {
                    const auto ref = scene->parentQuest->GetAliasedRef(alias).get();
                    const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                    if (actor && !actor->IsPlayerRef())
                        SKSE::log::info("scene {:X} still in phase {} after {}s ({}): {:X} {}", id, phase.index, kStalledAfter[phase.reports].count(),
                            Role(), actor->GetFormID(), Doing(actor));
                }
            }
        }

        // Slow motion on this game: a cutscene's slowdown that never starts, ends early or stays on.
        void ReportTimeSpeed()
        {
            static float last = 1.0f;
            const float  speed = RE::BSTimer::QGlobalTimeMultiplier();
            if (speed == last)
                return;
            // only the ends of a gradual change
            if ((speed < 1.0f) != (last < 1.0f))
                SKSE::log::info("game speed: {} -> {} ({})", last, speed, Role());
            last = speed;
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
                bool                         withPlayer = false;
                std::optional<std::uint32_t> cutShort;  // the phase that was still running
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
                        if (const auto it = g_phases.find(a_event->sceneId); it != g_phases.end()) {
                            cutShort = it->second.index;
                            g_phases.erase(it);
                        }
                        withPlayer = g_playerScenes.erase(a_event->sceneId) > 0;
                        if (withPlayer && g_playerScenes.empty())
                            g_checkAt = clock::now() + kLeftoverDelay;
                    }
                }
                if (!withPlayer && !Allowed(a_event->sceneId))
                    return RE::BSEventNotifyControl::kContinue;
                if (cutShort) {
                    if (const auto tasks = SKSE::GetTaskInterface())
                        tasks->AddTask([id = a_event->sceneId, phase = *cutShort] { ReportCutShort(id, phase); });
                }
                if (begin) {
                    SKSE::log::info("scene {:X} begins ({}, {}{})", a_event->sceneId, Quest(scene), Role(), withPlayer ? ", with the player" : "");
                } else {
                    const auto locks = Locks();
                    SKSE::log::info("scene {:X} ends ({}, {}{}){}", a_event->sceneId, Quest(scene), Role(), withPlayer ? ", with the player" : "",
                        locks.empty() ? "" : "; player: " + locks);
                }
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
                const bool begin = a_event->type == 0;
                {
                    std::scoped_lock l(g_lock);
                    if (begin)
                        g_phases.insert_or_assign(a_event->sceneId, RunningPhase{ a_event->phaseIndex, clock::now() });
                    else if (const auto it = g_phases.find(a_event->sceneId); it != g_phases.end() && it->second.index == a_event->phaseIndex)
                        g_phases.erase(it);
                }
                if (Allowed(a_event->sceneId))
                    SKSE::log::info("scene {:X} phase {} {}", a_event->sceneId, a_event->phaseIndex, begin ? "begins" : "ends");
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class ActionSink : public RE::BSTEventSink<RE::TESSceneActionEvent>
        {
        public:
            static ActionSink* Get()
            {
                static ActionSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSceneActionEvent* a_event, RE::BSTEventSource<RE::TESSceneActionEvent>*) override
            {
                if (a_event && Allowed(a_event->sceneId))
                    SKSE::log::info("scene {:X} action {} done (alias {})", a_event->sceneId, a_event->actionIndex, a_event->aliasId);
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
                if (a_event && g_questLimit.Allow(a_event->formID))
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
        events->AddEventSink<RE::TESSceneActionEvent>(ActionSink::Get());
        events->AddEventSink<RE::TESQuestStageEvent>(StageSink::Get());
    }

    void Tick()
    {
        ReportStalledPhases();
        ReportPlayer();
        ReportTimeSpeed();
        g_sceneLimit.Flush();
        g_questLimit.Flush();
        // The player's own scene, asked every tick: doesn't depend on when the game puts the player into a scene
        // relative to its begin event.
        if (const auto player = RE::PlayerCharacter::GetSingleton()) {
            const auto current = player->GetCurrentScene();
            const auto id = current ? current->GetFormID() : 0;
            if (id != g_polledScene) {
                SKSE::log::info("player: scene {:X} -> {:X} ({})", g_polledScene, id, Role());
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
        g_loggedLocks.clear();
        g_loggedPlace = 0;
    }
}
