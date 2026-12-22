#include "Net.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

#include "SkyrimTogether.h"

namespace EAT::Net
{
    namespace
    {
        constexpr const char* kChannel = "EnderalAllTogether.Sync";
        constexpr const char* kLeaderExport = "SkyrimTogetherGetPartyLeaderId";  // absol89's fork
        constexpr std::size_t kMaxQueued = 512;                                  // drop the oldest beyond this
        constexpr std::size_t kMaxInbox = 2048;                                  // received, not yet handled

        // The server allows 20 plugin messages per second per player (burst 40), shared by every plugin on that game, and
        // drops the rest silently. Ours: 12 per second, burst 20, the rest is left to the others. A message that doesn't
        // fit waits in the queue instead of being dropped by the server.
        constexpr double kTokensPerSecond = 12.0;
        constexpr double kMaxTokens = 20.0;

        using GetPartyLeaderId = std::uint32_t (*)();

        // A message waiting to go out (peer = its recipient, 0 for the whole party) or a packet that came in (peer = its
        // sender).
        struct Packet
        {
            std::uint32_t peer;
            std::string   bytes;
        };

        SkyrimTogether::IV1*          g_api = nullptr;
        SkyrimTogether::ChannelHandle g_channel = 0;
        GetPartyLeaderId              g_getLeader = nullptr;
        MessageHandler                g_onMessage;
        PeerHandler                   g_onPeer;
        std::mutex                    g_lock;
        std::set<std::uint32_t>       g_peers;
        bool                          g_wasInParty = false;
        std::deque<Packet>            g_urgent;
        std::deque<Packet>            g_bulk;
        std::vector<Packet>           g_inbox;  // received, not yet handled (DrainInbox)

        // IsReference() as last computed on the main thread or in a party callback: script threads read this instead of
        // asking Skyrim Together themselves.
        std::atomic<bool> g_referenceSnapshot{ true };
        std::atomic<bool> g_peersSnapshot{ false };

        double                                g_tokens = kMaxTokens;  // game thread
        std::chrono::steady_clock::time_point g_tokensAt{};

        // Skyrim Together's thread: kept until the game thread handles it (DrainInbox).
        void OnMessage(std::uint32_t a_sender, const char* a_bytes, std::size_t a_length)
        {
            if (!a_bytes || !a_length)
                return;
            std::scoped_lock l(g_lock);
            if (g_inbox.size() < kMaxInbox)
                g_inbox.push_back({ a_sender, std::string(a_bytes, a_length) });
        }

        void Refill()
        {
            const auto now = std::chrono::steady_clock::now();
            if (g_tokensAt != std::chrono::steady_clock::time_point{})
                g_tokens = (std::min)(kMaxTokens, g_tokens + std::chrono::duration<double>(now - g_tokensAt).count() * kTokensPerSecond);
            g_tokensAt = now;
        }

        // Moves messages for a_to from the front of a_queue into a_packet while they fit. Under g_lock.
        void Fill(std::string& a_packet, std::deque<Packet>& a_queue, std::uint32_t a_to)
        {
            while (!a_queue.empty() && a_queue.front().peer == a_to) {
                const auto& next = a_queue.front().bytes;
                if (!a_packet.empty() && a_packet.size() + 1 + next.size() > SkyrimTogether::kMaxMessageSize)
                    break;
                if (!a_packet.empty())
                    a_packet += kSeparator;
                a_packet += next;
                a_queue.pop_front();
            }
        }

        void OnPartyChanged(std::uint32_t a_player, bool a_joined)
        {
            if (g_api && a_player == g_api->GetLocalPlayerId())
                return;  // only the others are peers
            {
                std::scoped_lock l(g_lock);
                if (a_joined)
                    g_peers.insert(a_player);
                else
                    g_peers.erase(a_player);
            }
            if (g_onPeer)
                g_onPeer(a_player, a_joined);
        }
    }

    bool Connect(MessageHandler a_onMessage, PeerHandler a_onPeer)
    {
        const auto exe = REX::W32::GetModuleHandleW(nullptr);
        const auto request = reinterpret_cast<SkyrimTogether::RequestPluginAPI>(REX::W32::GetProcAddress(exe, SkyrimTogether::kRequestExport));
        if (!request) {
            SKSE::log::info("Skyrim Together plugin API not found (not running under API-Together): staying inactive");
            return false;
        }
        g_api = static_cast<SkyrimTogether::IV1*>(request(1));
        if (!g_api) {
            SKSE::log::warn("Skyrim Together refused plugin API version 1: staying inactive");
            return false;
        }
        g_getLeader = reinterpret_cast<GetPartyLeaderId>(REX::W32::GetProcAddress(exe, kLeaderExport));
        if (!g_getLeader) {
            SKSE::log::warn("this Skyrim Together build doesn't report the party leader ({}): staying inactive", kLeaderExport);
            g_api = nullptr;
            return false;
        }
        g_onMessage = std::move(a_onMessage);
        g_onPeer = std::move(a_onPeer);
        g_channel = g_api->RegisterChannel(kChannel, OnMessage, OnPartyChanged);
        if (!g_channel) {
            SKSE::log::warn("could not register channel {}: staying inactive", kChannel);
            g_api = nullptr;
            return false;
        }
        SKSE::log::info("connected to Skyrim Together, channel {}", kChannel);
        return true;
    }

    bool IsConnected()
    {
        return g_api && g_channel;
    }

    void Queue(std::string a_message, std::uint32_t a_to, bool a_bulk)
    {
        if (!IsConnected() || a_message.empty() || a_message.size() > SkyrimTogether::kMaxMessageSize)
            return;
        if (a_message.find(kSeparator) != std::string::npos) {
            SKSE::log::warn("message contains the packing separator, not sent: {}", a_message.substr(0, 40));
            return;
        }
        // Alone (in no party, or the only one in it), a message for the whole party reaches nobody: the send would only
        // use up the budget. Peers as of this frame (the snapshot: callers include script threads). "R" goes anyway: it is
        // queued the moment someone joins, possibly before this frame's snapshot.
        const bool askState = a_message == Msg::kAskState;
        if (a_to == 0 && !g_peersSnapshot && !askState)
            return;
        std::scoped_lock l(g_lock);
        auto&            queue = a_bulk ? g_bulk : g_urgent;
        if (askState)  // one pending state request is enough
            for (const auto& queued : queue)
                if (queued.bytes == Msg::kAskState && queued.peer == a_to)
                    return;
        if (queue.size() >= kMaxQueued)
            queue.pop_front();
        queue.push_back({ a_to, std::move(a_message) });
    }

    void ClearQueues()
    {
        std::scoped_lock l(g_lock);
        g_urgent.clear();
        g_bulk.clear();
        g_inbox.clear();
    }

    void DrainInbox()
    {
        std::vector<Packet> inbox;
        {
            std::scoped_lock l(g_lock);
            inbox.swap(g_inbox);
        }
        if (!g_onMessage)
            return;
        for (const auto& packet : inbox) {
            // One packet carries several messages, in the order they were queued.
            for (std::size_t pos = 0; pos <= packet.bytes.size();) {
                const auto end = (std::min)(packet.bytes.find(kSeparator, pos), packet.bytes.size());
                if (end > pos)
                    g_onMessage(packet.peer, std::string_view(packet.bytes).substr(pos, end - pos));
                pos = end + 1;
            }
        }
    }

    void Pump()
    {
        if (!IsConnected())
            return;
        Refill();
        if (g_tokens < 1.0)
            return;  // the queue waits: the server would drop it
        std::uint32_t to = 0;
        std::string   packet;
        {
            std::scoped_lock l(g_lock);
            if (!g_urgent.empty()) {
                to = g_urgent.front().peer;
                Fill(packet, g_urgent, to);
            } else if (!g_bulk.empty()) {
                to = g_bulk.front().peer;
            } else {
                return;
            }
            Fill(packet, g_bulk, to);  // bulk only fills what's left
        }
        if (packet.empty())
            return;
        g_tokens -= 1.0;
        const auto result = to ? g_api->SendTo(g_channel, to, packet.data(), packet.size()) : g_api->Send(g_channel, packet.data(), packet.size());
        if (result == SkyrimTogether::SendResult::kTooLarge || result == SkyrimTogether::SendResult::kBadChannel) {
            SKSE::log::warn("message rejected ({}): {}", static_cast<int>(result), packet.substr(0, 40));
        } else if (result != SkyrimTogether::SendResult::kOk) {
            // Not connected or not in a party (the party ended between queueing and now): lost. Once a minute at most.
            static std::chrono::steady_clock::time_point lastLogged{};
            if (const auto now = std::chrono::steady_clock::now(); now - lastLogged > std::chrono::minutes(1)) {
                lastLogged = now;
                SKSE::log::info("message not sent ({}): {}", result == SkyrimTogether::SendResult::kNotConnected ? "not connected" : "not in a party",
                    packet.substr(0, 40));
            }
        }
    }

    bool InParty()
    {
        return IsConnected() && g_api->IsInParty();
    }

    bool HasPeers()
    {
        const bool       inParty = InParty();
        std::scoped_lock l(g_lock);
        // Left the party: forget its members (rejoining reports them again). Only then: the first ones can be reported just
        // before IsInParty turns true, and only once.
        if (std::exchange(g_wasInParty, inParty) && !inParty)
            g_peers.clear();
        return inParty && !g_peers.empty();
    }

    std::uint32_t LocalId()
    {
        return IsConnected() ? g_api->GetLocalPlayerId() : 0;
    }

    std::uint32_t LeaderId()
    {
        return g_getLeader && InParty() ? g_getLeader() : 0;
    }

    namespace
    {
        // IsReference() once HasPeers() is known.
        bool IsReference(bool a_hasPeers)
        {
            if (!a_hasPeers)
                return true;  // alone (or not in co-op): this game is the reference
            const auto self = LocalId();
            if (!self)
                return true;
            return LeaderId() == self;
        }
    }

    bool IsReference()
    {
        return IsReference(HasPeers());
    }

    void RefreshSnapshots()
    {
        const bool peers = HasPeers();  // once per frame: it locks and asks Skyrim Together
        g_peersSnapshot = peers;
        g_referenceSnapshot = IsReference(peers);
    }

    bool IsReferenceSnapshot()
    {
        return g_referenceSnapshot;
    }

    bool HasPeersSnapshot()
    {
        return g_peersSnapshot;
    }
}
