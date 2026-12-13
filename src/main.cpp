// Enderal AllTogether: keeps Enderal's story state the same for everyone in a Skyrim Together party.
// Requires Skyrim Together built from absol89's API-Together fork, which provides the plugin API.
//
//   Net           messages to/from the party through Skyrim Together; who the reference (leader) is
//   SyncList      which global variables are shared, and how
//   GlobalSync    relationships, quest counters, story choices
//   SharedValues  small shared values for patched scripts (house furniture), kept in the save
//   ObjectiveSync quest objectives shown, completed or failed outside stage fragments
//   Party         scenes and travel: one machine places NPCs, releases and Myrad trips are shared, unstuck key
//   Voice         lines spoken by talking activators (a painting), which Skyrim Together doesn't relay
//
// Alignment: a game that loads a save, joins a party or becomes the party leader asks the others for their state ("R")
// instead of sending its own, and only games that have been in sync for a while answer or send check-ups. Every value
// also carries when it last changed (kept in the save), and a snapshot never undoes a newer change: newest change wins,
// not whoever leads. So an older save loaded by anyone, leader included, never overwrites the party.
#include <atomic>
#include <chrono>
#include <format>
#include <thread>
#include <vector>

#include "GlobalSync.h"
#include "Keys.h"
#include "Net.h"
#include "ObjectiveSync.h"
#include "Papyrus.h"
#include "Party.h"
#include "SharedValues.h"
#include "Vision.h"
#include "Voice.h"
#include "Work.h"

namespace
{
    using namespace std::chrono;

    constexpr float kSettledSeconds = 10.0f;  // in game this long: trusted to answer state requests
    constexpr float kAskTimeout = 10.0f;      // nobody answered: this save's state is the party's

    // The network side runs at most this often (the server's tick at 60 Hz), with the polls, so at 120 fps they don't
    // run twice per network tick for nothing.
    constexpr auto kNetPeriod = microseconds(16667);

    std::atomic<bool>          g_frameQueued{ false };
    steady_clock::time_point   g_lastNetTick{};  // main thread
    std::atomic<bool>          g_checkupQueued{ false };
    std::atomic<std::uint32_t> g_loggedLeader{ 0 };
    steady_clock::time_point   g_askedAt{};  // main thread: when this game last asked the party for its state
    bool                       g_wasReference = true;  // main thread: last tick's IsReference() while in a party
    bool                       g_hadPeers = false;     // main thread: last tick's HasPeers()

    // Main thread. Single changes (A|, S|, M|, K|) that arrive while this game waits for the party's state. They are
    // sent urgently and can overtake the state, which is bulk: applied to the stale save first, they got a newer stamp
    // than the state, the state was then refused as older and the "newer" stale value was sent back to the party.
    // They are applied once the whole state arrived ("L|", sent after it), on top of it.
    constexpr std::size_t                                    kMaxPending = 512;
    std::vector<std::pair<std::uint32_t, std::string>>       g_pending;

    void AddTask(std::function<void()> a_task)
    {
        if (const auto tasks = SKSE::GetTaskInterface())
            tasks->AddTask(std::move(a_task));
    }

    bool Settled()
    {
        return EAT::GlobalSync::InGame() && EAT::GlobalSync::IsAligned() && EAT::GlobalSync::SecondsInGame() >= kSettledSeconds;
    }

    void SendState(std::uint32_t a_to)
    {
        EAT::GlobalSync::QueueSnapshot(a_to);
        EAT::SharedValues::QueueSnapshot(a_to);
        EAT::ObjectiveSync::QueueSnapshot(a_to);
        EAT::Net::Queue("L|", a_to, true);  // the end of the state: bulk is sent in order, so everything above arrived
    }

    void Dispatch(std::uint32_t a_sender, const std::string& a_message);

    // This game's state now matches the party's: changes that came in meanwhile go on top of it.
    void BecomeAligned(const char* a_why)
    {
        if (!EAT::GlobalSync::IsAligned())
            SKSE::log::info("{}{}", a_why, g_pending.empty() ? std::string{} : std::format(", applying {} change(s) that came meanwhile", g_pending.size()));
        EAT::GlobalSync::SetAligned(true);
        auto pending = std::move(g_pending);
        g_pending.clear();
        for (const auto& [sender, message] : pending)
            Dispatch(sender, message);
    }

    bool IsSingleChange(const std::string& a_message)
    {
        return a_message.starts_with("A|") || a_message.starts_with("S|") || a_message.starts_with("M|") || a_message.starts_with("K|") ||
               a_message.starts_with("KC|");
    }

    // Main thread: a message from another player.
    void Dispatch(std::uint32_t a_sender, const std::string& a_message)
    {
        if (a_message == "L|") {  // the party's whole state arrived
            if (EAT::GlobalSync::InGame())
                BecomeAligned("the party's state arrived");
        } else if (EAT::GlobalSync::InGame() && !EAT::GlobalSync::IsAligned() && IsSingleChange(a_message)) {
            if (g_pending.size() < kMaxPending)
                g_pending.emplace_back(a_sender, a_message);
        } else if (a_message == "R") {  // someone just loaded or joined and asks for the party's state
            if (Settled())
                SendState(a_sender);
        } else if (a_message.starts_with("X|") || a_message.starts_with("T|") || a_message.starts_with("Y|") || a_message.starts_with("W|") ||
                   a_message.starts_with("E|") || a_message.starts_with("B|")) {
            if (EAT::GlobalSync::InGame())
                EAT::Party::Apply(a_sender, a_message);
        } else if (a_message.starts_with("V|")) {
            if (EAT::GlobalSync::InGame())
                EAT::Voice::Apply(a_message);
        } else if (a_message.starts_with("O|") || a_message.starts_with("ON|")) {
            if (EAT::GlobalSync::InGame())
                EAT::ObjectiveSync::Apply(a_message);
        } else if (a_message.starts_with("K")) {
            if (EAT::GlobalSync::InGame())
                EAT::SharedValues::Apply(a_sender, a_message);
        } else {
            EAT::GlobalSync::Apply(a_sender, a_message);
        }
    }

    // Until the party answers (or nobody does within kAskTimeout), this game sends no check-ups and answers no requests.
    void AskForState(const char* a_why)
    {
        SKSE::log::info("{}: asking the others for their state", a_why);
        EAT::GlobalSync::SetAligned(false);
        g_pending.clear();
        g_askedAt = steady_clock::now();
        EAT::Net::Queue("R");
    }

    // A save was loaded or a game started: alone, its state is right; in a party, ask first.
    void OnGameLoaded()
    {
        EAT::GlobalSync::OnGameLoaded();
        EAT::ObjectiveSync::OnGameLoaded();
        g_hadPeers = EAT::Net::IsConnected() && EAT::Net::HasPeers();
        g_wasReference = EAT::Net::IsReference();
        if (g_hadPeers)
            AskForState("loaded in a party");
        else
            BecomeAligned("loaded alone");
    }

    // Game thread, up to 60 times per second (not on the main menu or a loading screen).
    void Tick()
    {
        EAT::GlobalSync::Poll();
        // Between a save's unloading and the next one's loading the player still reports the old game's state (a
        // bleedout, a pending arrival): the party's player checks wait for the new game.
        if (EAT::GlobalSync::InGame()) {
            EAT::ObjectiveSync::Poll();
            EAT::Party::Tick();
        }
        EAT::Voice::Tick();
        EAT::Net::Pump();
        EAT::Papyrus::CheckCallRates();
        if (EAT::GlobalSync::InGame() && !EAT::GlobalSync::IsAligned() &&
            duration<float>(steady_clock::now() - g_askedAt).count() >= kAskTimeout) {
            BecomeAligned("no answer from the party: keeping this game's state");
        }
        const auto leader = EAT::Net::LeaderId();
        if (g_loggedLeader.exchange(leader) != leader && leader)
            SKSE::log::info("party leader: {} (this client: {}{})", leader, EAT::Net::LocalId(), leader == EAT::Net::LocalId() ? ", leading" : "");
        // Leadership moved here from another player in the same party (the leader left or reconnected): catch up with
        // the party before sending check-ups as the reference. Not when a party forms around this game: then a friend
        // just joined, and this game must stay ready to send them its state. Works with or without the leader export
        // (without it the reference is the lowest player ID, which changes when that player leaves).
        const bool hasPeers = EAT::Net::HasPeers();
        const bool reference = EAT::Net::IsReference();
        if (EAT::GlobalSync::InGame() && g_hadPeers && hasPeers && !g_wasReference && reference)
            AskForState("became the party's reference");
        // Joined a party (not as its reference): take the party's state, holding back single changes until it's all
        // here, like a save loaded in a party. The reference answers the request ("R"), so it needn't push on join.
        else if (EAT::GlobalSync::InGame() && !g_hadPeers && hasPeers && !reference)
            AskForState("joined a party");
        g_hadPeers = hasPeers;
        g_wasReference = reference;
    }

    bool InWorld()
    {
        const auto ui = RE::UI::GetSingleton();
        return ui && !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
    }

    // Main thread, every frame, menus included (a gameplay-only hook would stop while a menu is open).
    void Frame()
    {
        EAT::Net::RefreshReference();  // for IsDesignatedPlayer on script threads
        EAT::Net::RefreshPeers();      // for ShareTravel on script threads
        EAT::Net::DrainInbox();        // always: received messages, in order
        if (!InWorld())
            return;
        EAT::Work::Drain();  // state changes scripts asked for (vision starts...): all in this frame
        const auto now = steady_clock::now();
        if (now - g_lastNetTick < kNetPeriod)
            return;
        g_lastNetTick = now;
        Tick();
    }

    // Queues the frame's work, at most one pending, so nothing piles up during a loading screen: the SKSE task queue
    // runs once per frame (re-queuing from inside a task would loop within the same frame). A full check-up every 30 s
    // from the reference corrects lost messages.
    void Worker()
    {
        auto lastCheckup = steady_clock::now();
        for (;;) {
            std::this_thread::sleep_for(4ms);  // well under a frame even at 144 fps
            if (!g_frameQueued.exchange(true))
                AddTask([] {
                    Frame();
                    g_frameQueued = false;  // after: never twice in the same frame
                });
            if (steady_clock::now() - lastCheckup > 30s && !g_checkupQueued.exchange(true)) {
                lastCheckup = steady_clock::now();
                AddTask([] {
                    // Skipped while an earlier check-up is still being sent (snapshots drain slowly): no backlog.
                    if (EAT::Net::HasPeers() && EAT::Net::IsReference() && Settled() && !EAT::Net::HasBulkQueued())
                        SendState(0);
                    g_checkupQueued = false;
                });
            }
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
            if (EAT::Net::Connect(
                    [](std::uint32_t a_sender, std::string a_message) { Dispatch(a_sender, a_message); },  // game thread (DrainInbox)
                    [](std::uint32_t a_player, bool a_joined) {  // Skyrim Together's thread; joining is noticed in Tick (HasPeers)
                        if (!a_joined)
                            AddTask([a_player] { EAT::Party::OnPeerLeft(a_player); });
                    }))
                std::thread(Worker).detach();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            g_pending.clear();
            EAT::Work::Clear();
            EAT::GlobalSync::OnGameUnloaded();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            OnGameLoaded();
            break;
        default:
            break;
        }
    });
    return true;
}
