// Enderal AllTogether: keeps Enderal's story state the same for everyone in a Skyrim Together party.
// The party sync needs Skyrim Together built from absol89's API-Together fork, which provides the plugin API. Without
// it (or alone) only the script helpers run: Papyrus natives and the vision work queue.
//
//   Net           messages to/from the party through Skyrim Together; who the reference (leader) is
//   SyncList      which global variables are shared, and how
//   GlobalSync    relationships, quest counters, story choices
//   SharedValues  small shared values for patched scripts (house furniture), kept in the save; tavern game heartbeat
//   ObjectiveSync quest objectives shown, completed or failed outside stage fragments
//   Party         scenes and travel: one machine places NPCs, releases and Myrad trips are shared, unstuck
//   SceneLog      the story's timeline in the log: scenes, their phases, stages, what a cutscene left locked
//   Voice         lines Skyrim Together doesn't get across: talking activators (a painting), dropped scene lines
//   Vision        what a vision's start and end change in the world, done on the main thread
//   Keys          the unstuck key (and the debug bench key)
//   Work          state changes natives ask for from script threads, run on the main thread
//   Papyrus       calls into EnderalAllTogether.psc
//
// Joining: a game that loads a save in a party, or joins one, asks the leader for the party's state ("R") and takes
// it as it is: the leader's game is the reference. After that every change is sent the moment it happens. Playing by
// Skyrim Together's rules (always together, one leader) nothing else is needed to stay in step.
#include <atomic>
#include <chrono>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "GlobalSync.h"
#include "Keys.h"
#include "LineScripts.h"
#include "Msg.h"
#include "Net.h"
#include "ObjectiveSync.h"
#include "Papyrus.h"
#include "Party.h"
#include "SceneLog.h"
#include "SharedValues.h"
#include "Vision.h"
#include "Voice.h"
#include "Work.h"

namespace
{
    using namespace std::chrono;

    // The network side runs at most this often (the server's tick at 60 Hz), with the polls, so at 120 fps they don't
    // run twice per network tick for nothing.
    constexpr auto kNetPeriod = microseconds(16667);

    std::atomic<bool>          g_frameQueued{ false };
    steady_clock::time_point   g_lastNetTick{};  // main thread
    steady_clock::time_point   g_lastRefresh{};  // main thread: last RefreshSnapshots
    std::atomic<std::uint32_t> g_loggedLeader{ 0 };
    bool                       g_hadPeers = false;  // main thread: last tick's HasPeers()
    bool                       g_onMainMenu = false;  // main thread: last frame's main menu state

    bool AddTask(std::function<void()> a_task)
    {
        const auto tasks = SKSE::GetTaskInterface();
        if (!tasks)
            return false;
        tasks->AddTask(std::move(a_task));
        return true;
    }

    // The leader answers a joining player with its whole state.
    void SendState(std::uint32_t a_to)
    {
        EAT::GlobalSync::QueueSnapshot(a_to);
        EAT::SharedValues::QueueSnapshot(a_to);
        EAT::ObjectiveSync::QueueSnapshot(a_to);
    }

    // Main thread: a message from another player, handed to the module that owns its prefix (Msg.h).
    void Dispatch(std::uint32_t a_sender, const std::string& a_message)
    {
        using namespace EAT;
        if (!GlobalSync::InGame())
            return;
        if (a_message == Msg::kAskState) {
            if (Net::IsReference())
                SendState(a_sender);
            return;
        }
        using Apply = void (*)(std::uint32_t, const std::string&);
        static constexpr std::pair<std::string_view, Apply> kRoutes[] = {
            { Msg::kRelease, Party::Apply },
            { Msg::kTravel, Party::Apply },
            { Msg::kMountReset, Party::Apply },
            { Msg::kSlowTime, Party::Apply },
            { Msg::kFrenzy, Party::Apply },
            { Msg::kSceneStep, Party::Apply },
            { Msg::kVoice, [](std::uint32_t, const std::string& a_text) { Voice::Apply(a_text); } },
            { Msg::kLineScript, [](std::uint32_t, const std::string& a_text) { LineScripts::Apply(a_text); } },
            { Msg::kObjective, [](std::uint32_t, const std::string& a_text) { ObjectiveSync::Apply(a_text); } },
            { Msg::kObjectives, [](std::uint32_t, const std::string& a_text) { ObjectiveSync::Apply(a_text); } },
            { Msg::kValue, SharedValues::Apply },
            { Msg::kCount, SharedValues::Apply },
            { Msg::kValues, SharedValues::Apply },
            { Msg::kAddGlobal, GlobalSync::Apply },
            { Msg::kSetGlobal, GlobalSync::Apply },
            { Msg::kMaxGlobal, GlobalSync::Apply },
            { Msg::kGlobals, GlobalSync::Apply },
        };
        for (const auto& [prefix, apply] : kRoutes)
            if (a_message.starts_with(prefix))
                return apply(a_sender, a_message);
    }

    void AskForState(const char* a_why)
    {
        SKSE::log::info("{}: asking the leader for the party's state", a_why);
        EAT::Net::Queue(std::string(EAT::Msg::kAskState));
        EAT::GlobalSync::AwaitState();
    }

    void OnGameLoaded()
    {
        EAT::GlobalSync::OnGameLoaded();
        EAT::ObjectiveSync::OnGameLoaded();
        g_hadPeers = EAT::Net::IsConnected() && EAT::Net::HasPeers();
        if (g_hadPeers && !EAT::Net::IsReference())
            AskForState("loaded in a party");
    }

    // Game thread, up to 60 times per second (not on the main menu or a loading screen).
    void Tick()
    {
        // Joined a party: ask for its state before this game's own changes go out (they wait for it).
        const bool hasPeers = EAT::Net::HasPeers();
        if (EAT::GlobalSync::InGame() && !g_hadPeers && hasPeers && !EAT::Net::IsReference())
            AskForState("joined a party");
        g_hadPeers = hasPeers;
        EAT::GlobalSync::Poll();
        // Between a save's unloading and the next one's loading the player still reports the old game's state (a
        // bleedout, a pending arrival): the party's player checks wait for the new game.
        if (EAT::GlobalSync::InGame()) {
            EAT::ObjectiveSync::Poll();
            EAT::Party::Tick();
            EAT::SharedValues::Tick();
            EAT::Voice::Tick();
            EAT::LineScripts::Tick();
        }
        EAT::Net::Pump();
        EAT::Papyrus::CheckCallRates();
        const auto leader = EAT::Net::LeaderId();
        if (g_loggedLeader.exchange(leader) != leader && leader)
            SKSE::log::info("party leader: {} (this client: {}{})", leader, EAT::Net::LocalId(), leader == EAT::Net::LocalId() ? ", leading" : "");
    }

    bool InWorld()
    {
        const auto ui = RE::UI::GetSingleton();
        return ui && !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
    }

    // Main thread, every frame, menus included (a gameplay-only hook would stop while a menu is open).
    void Frame()
    {
        const bool connected = EAT::Net::IsConnected();
        // For IsDesignatedPlayer, ShareTravel and the like on script threads. At the network's 60 Hz, not every frame
        // (at 144 fps that was more than twice as often for nothing), and also in menus: scripts still run there. Never
        // settled once: the leader changes when they leave or drop, and the party when someone joins or it ends.
        if (const auto now = steady_clock::now(); connected && now - g_lastRefresh >= kNetPeriod) {
            g_lastRefresh = now;
            EAT::Net::RefreshSnapshots();
        }
        // Quitting to the main menu loads nothing, so neither kPreLoadGame nor the co-save revert comes: the old game
        // ends when the main menu opens, and the party's messages wait for the next one (Dispatch). Only when it opens:
        // a new game (or a load) can begin while it's still open.
        const auto ui = RE::UI::GetSingleton();
        const bool onMainMenu = ui && ui->IsMenuOpen(RE::MainMenu::MENU_NAME);
        const bool mainMenuOpened = onMainMenu && !g_onMainMenu;
        g_onMainMenu = onMainMenu;
        if (mainMenuOpened && EAT::GlobalSync::InGame()) {
            SKSE::log::info("back on the main menu");
            EAT::GlobalSync::OnGameUnloaded();
        }
        if (connected)
            EAT::Net::DrainInbox();  // in menus too: received messages, in order (Dispatch drops them outside a game)
        if (!InWorld())
            return;
        EAT::Work::Drain();  // state changes scripts asked for (vision starts...): all in this frame, also when alone
        EAT::SceneLog::Tick();  // also when alone: a cutscene's leftovers are worth knowing solo too
        if (!connected)
            return;
        const auto now = steady_clock::now();
        if (now - g_lastNetTick < kNetPeriod)
            return;
        g_lastNetTick = now;
        Tick();
    }

    // Queues the frame's work, at most one pending, so nothing piles up during a loading screen: the SKSE task queue
    // runs once per frame (re-queuing from inside a task would loop within the same frame).
    void Worker()
    {
        for (;;) {
            std::this_thread::sleep_for(4ms);  // well under a frame even at 144 fps
            if (g_frameQueued.exchange(true))
                continue;
            const bool queued = AddTask([] {
                Frame();
                g_frameQueued = false;  // after: never twice in the same frame
            });
            if (!queued)
                g_frameQueued = false;  // no task interface (yet): try again next time
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    SKSE::GetPapyrusInterface()->Register(EAT::SharedValues::RegisterPapyrus);
    SKSE::GetPapyrusInterface()->Register(EAT::Party::RegisterPapyrus);
    SKSE::GetPapyrusInterface()->Register(EAT::Vision::RegisterPapyrus);
    EAT::SharedValues::RegisterSerialization();

    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            EAT::GlobalSync::Init();
            EAT::ObjectiveSync::Init();
            EAT::Keys::Install();
            EAT::Voice::Install();
            EAT::LineScripts::Install();
            EAT::SceneLog::Install();
            EAT::Net::Connect(
                [](std::uint32_t a_sender, std::string a_message) { Dispatch(a_sender, a_message); },  // game thread (DrainInbox)
                [](std::uint32_t a_player, bool a_joined) {  // Skyrim Together's thread; joining is noticed in Tick (HasPeers)
                    if (!a_joined)
                        AddTask([a_player] { EAT::Party::OnPeerLeft(a_player); });
                });
            // Also without Skyrim Together: the vision natives wait for the work queue, which Frame() runs.
            std::thread(Worker).detach();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            EAT::GlobalSync::OnGameUnloaded();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
            if (a_msg->data)  // the load worked (a failed one leaves the game on the main menu)
                OnGameLoaded();
            break;
        case SKSE::MessagingInterface::kNewGame:
            OnGameLoaded();
            break;
        default:
            break;
        }
    });
    return true;
}
