#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include "Msg.h"

// Talking to the other party members through Skyrim Together. Outgoing messages are queued and sent from the game
// thread up to 60 times a second, packed: one send carries as many queued messages as fit in 256 bytes, separated by
// kSeparator. Sends stay within our own budget of 12 per second, burst 20 (the server allows 20 per second, burst 40,
// across all plugins, and silently drops the rest). Urgent messages go before bulk state. Incoming messages arrive on
// Skyrim Together's thread and are handled on the game thread (DrainInbox).
namespace EAT::Net
{
    using MessageHandler = std::function<void(std::uint32_t a_sender, std::string_view a_message)>;
    using PeerHandler = std::function<void(std::uint32_t a_player, bool a_joined)>;

    // Separates the messages packed into one send. Never part of a message (Queue refuses those).
    inline constexpr char kSeparator = '\x1e';

    // Finds the API and registers our channel. a_onMessage runs on the game thread, from DrainInbox. False when not
    // running under Skyrim Together (API-Together).
    bool Connect(MessageHandler a_onMessage, PeerHandler a_onPeer);
    bool IsConnected();

    // Queue a message for the whole party (a_to = 0) or one player. Bulk messages (the state sent to a joining player)
    // wait behind everything else, so a scene release or a Myrad trip is never stuck behind it.
    void Queue(std::string a_message, std::uint32_t a_to = 0, bool a_bulk = false);

    // Drops everything not yet sent or handled (a save is loading: it belongs to the old game).
    void ClearQueues();

    // Hands every received message to the handler, in order. Game thread, every frame.
    void DrainInbox();

    // Sends the next packet of queued messages, if the budget allows. Game thread, at most 60 times per second.
    void Pump();

    bool          InParty();
    bool          HasPeers();
    std::uint32_t LocalId();

    // The party member whose game is the reference for shared state and places NPCs in scenes: the Skyrim Together
    // party leader (SkyrimTogetherGetPartyLeaderId). True when playing alone.
    bool IsReference();

    // IsReference() and HasPeers() for script threads: snapshots refreshed on the main thread every frame
    // (RefreshSnapshots), so scripts never call into Skyrim Together from their own thread. Never refreshed from Skyrim
    // Together's own thread either (a join reported before IsInParty turns true would clear the peers there).
    void RefreshSnapshots();
    bool IsReferenceSnapshot();
    bool HasPeersSnapshot();

    // The leader's player ID, 0 when not in a party.
    std::uint32_t LeaderId();

    // Messages are split into chunks that fit the API's size limit.
    inline constexpr std::size_t kMaxMessage = 250;

    // A state sent to one player in as few bulk messages as fit: each starts with the prefix, items are appended whole.
    class Chunker
    {
    public:
        Chunker(std::string_view a_prefix, std::uint32_t a_to) : _prefix(a_prefix), _to(a_to), _chunk(a_prefix) {}

        void Add(std::string_view a_item)
        {
            if (_prefix.size() + a_item.size() > kMaxMessage) {
                SKSE::log::warn("state item too long to send, skipped: {}", a_item.substr(0, 40));
                return;
            }
            if (_chunk.size() + a_item.size() > kMaxMessage)
                Flush();
            _chunk += a_item;
        }

        void Flush()
        {
            if (_chunk.size() > _prefix.size())
                Queue(std::exchange(_chunk, std::string(_prefix)), _to, true);
        }

    private:
        std::string_view _prefix;
        std::uint32_t    _to;
        std::string      _chunk;
    };
}
