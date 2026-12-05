#pragma once

#include <cstdint>
#include <functional>
#include <string>

// Talking to the other party members through Skyrim Together. Outgoing messages are queued and sent from the game
// thread up to 60 times a second, packed: one send carries as many queued messages as fit in 256 bytes, separated by
// kSeparator. Sends stay within our own budget of 12 per second, burst 20 (the server allows 20 per second, burst 40,
// across all plugins, and silently drops the rest). Urgent messages go before bulk state. Incoming messages arrive on
// Skyrim Together's thread and are handled on the game thread (DrainInbox).
namespace EAT::Net
{
    using MessageHandler = std::function<void(std::uint32_t a_sender, std::string a_message)>;
    using PeerHandler = std::function<void(std::uint32_t a_player, bool a_joined)>;

    // Separates the messages packed into one send. Never part of a message (Queue refuses those).
    inline constexpr char kSeparator = '\x1e';

    // Finds the API and registers our channel. a_onMessage runs on the game thread, from DrainInbox. False when not
    // running under Skyrim Together (API-Together).
    bool Connect(MessageHandler a_onMessage, PeerHandler a_onPeer);
    bool IsConnected();

    // Queue a message for the whole party (a_to = 0) or one player. Bulk messages (state snapshots) wait behind
    // everything else, so a scene release or a Myrad trip is never stuck behind a check-up.
    void Queue(std::string a_message, std::uint32_t a_to = 0, bool a_bulk = false);

    // True while state snapshots are still waiting to be sent.
    bool HasBulkQueued();

    // Drops everything not yet sent (a save is loading: its messages belong to the old game).
    void ClearOutbox();

    // Hands every received message to the handler, in order. Game thread, every frame.
    void DrainInbox();

    // Sends the next packet of queued messages, if the budget allows. Game thread, at most 60 times per second.
    void Pump();

    bool InParty();
    bool HasPeers();
    std::uint32_t LocalId();

    // The party member whose game is the reference for shared state and places NPCs in scenes: the Skyrim Together
    // party leader when the executable exports it (SkyrimTogetherGetPartyLeaderId), otherwise the lowest player ID.
    // True when playing alone.
    bool IsReference();

    // IsReference() for script threads: a snapshot refreshed on the main thread every frame (RefreshReference) and when
    // the party changes, so scripts never call into Skyrim Together from their own thread.
    void RefreshReference();
    bool IsReferenceSnapshot();
    // HasPeers() for script threads: refreshed on the main thread every frame (RefreshPeers), never from Skyrim Together's
    // own thread (a join reported before IsInParty turns true would clear the peers there).
    void RefreshPeers();
    bool HasPeersSnapshot();

    // The leader's player ID, 0 when unknown (no party, or an executable without the export).
    std::uint32_t LeaderId();

    // Messages are split into chunks that fit the API's size limit.
    inline constexpr std::size_t kMaxMessage = 250;
}
