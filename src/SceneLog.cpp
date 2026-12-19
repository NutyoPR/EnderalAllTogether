#include "SceneLog.h"

#include <chrono>
#include <cstddef>
#include <format>
#include <mutex>
#include <string>
#include <unordered_set>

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
                if (a_event)
                    SKSE::log::info("scene {:X} phase {} {}", a_event->sceneId, a_event->phaseIndex, a_event->type == 0 ? "begins" : "ends");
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
    }
}
