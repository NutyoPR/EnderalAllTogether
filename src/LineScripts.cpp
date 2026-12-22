#include "LineScripts.h"

#include <chrono>
#include <deque>
#include <format>
#include <mutex>

#include "Forms.h"
#include "Net.h"
#include "Parse.h"

namespace EAT::LineScripts
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        // Skyrim Together's copy of the dialogue menu for the players who watch the leader's conversation.
        constexpr const char* kPartyDialogueMenu = "STR Party Dialogue Menu";
        // The last line's end comes in just after the conversation, and so the menu, closed.
        constexpr auto kMenuGrace = std::chrono::seconds(5);
        // Member: lines that come before the party menu shows (the first line starts as the conversation opens) wait
        // this long for it.
        constexpr auto kEarlyLineWait = std::chrono::seconds(3);
        // Leader: a line can start a moment before the dialogue menu counts as open (the greeting), and the last one end
        // a moment after it closed.
        constexpr auto        kPartnerGrace = std::chrono::milliseconds(1500);
        constexpr std::size_t kMaxHeld = 16;

        struct Line
        {
            RE::FormID        speaker{};
            RE::FormID        info{};
            bool              begin{};
            clock::time_point at{};
        };

        // Main thread (the tick and the party's messages).
        clock::time_point g_menuSeen{};
        std::deque<Line>  g_early;  // member: waiting for the party menu
        // Under g_lock: whether the topic info events always come on the main thread isn't checked.
        std::mutex        g_lock;
        std::deque<Line>  g_held;  // leader: waiting for the conversation to count as open
        RE::FormID        g_lastPartner{};
        clock::time_point g_lastPartnerAt{};

        bool TakesPart()
        {
            return g_menuSeen != clock::time_point{} && clock::now() - g_menuSeen <= kMenuGrace;
        }

        // The NPC this game's player is talking to in the dialogue menu. Under g_lock.
        bool IsConversationPartner(const RE::TESObjectREFR* a_speaker)
        {
            const auto topics = RE::MenuTopicManager::GetSingleton();
            if (!topics || !topics->menuOpen || !a_speaker)
                return false;
            const auto partner = topics->speaker.get();
            if (!partner || partner.get() != a_speaker)
                return false;
            g_lastPartner = a_speaker->GetFormID();
            g_lastPartnerAt = clock::now();
            return true;
        }

        void Send(const Line& a_line)
        {
            Net::Queue(std::format("{}{}|{:X}|{:X}", Msg::kLineScript, a_line.begin ? 'b' : 'e', a_line.speaker, a_line.info));
        }

        void Run(const Line& a_line)
        {
            const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_line.speaker);
            const auto info = RE::TESForm::LookupByID<RE::TESTopicInfo>(a_line.info);
            const auto vm = RE::SkyrimVM::GetSingleton();
            if (!speaker || !info || !vm)
                return;

            // As the engine sends it when a line starts or ends, but to the script engine alone: the other listeners (the
            // voice relay, Skyrim Together, other mods) would take it for a line spoken on this game.
            RE::TESTopicInfoEvent event{};
            event.speakerRef.reset(speaker);
            event.topicInfoFormID = a_line.info;
            event.type = a_line.begin ? RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin : RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
            static_cast<RE::BSTEventSink<RE::TESTopicInfoEvent>*>(vm)->ProcessEvent(&event, nullptr);
            SKSE::log::info("line scripts: ran the leader's line {:X} {} ({:X} speaking)", a_line.info, a_line.begin ? "begin" : "end", a_line.speaker);
        }

        void Hold(std::deque<Line>& a_queue, const Line& a_line)
        {
            if (a_queue.size() >= kMaxHeld)
                a_queue.pop_front();
            a_queue.push_back(a_line);
        }

        class TopicSink : public RE::BSTEventSink<RE::TESTopicInfoEvent>
        {
        public:
            static TopicSink* Get()
            {
                static TopicSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* a_event, RE::BSTEventSource<RE::TESTopicInfoEvent>*) override
            {
                // Only the leader's conversation.
                if (!a_event || !Net::IsReferenceSnapshot() || !Net::HasPeersSnapshot())
                    return RE::BSEventNotifyControl::kContinue;
                const auto speaker = a_event->speakerRef.get();
                // Scene lines run in every game's own copy of the scene: never sent (nor a line without a topic, nor a
                // spawned speaker, whose ID means another ref on the other games).
                const auto info = RE::TESForm::LookupByID<RE::TESTopicInfo>(a_event->topicInfoFormID);
                if (!speaker || IsTemporary(speaker->GetFormID()) || !info || !info->parentTopic || IsSceneLine(info))
                    return RE::BSEventNotifyControl::kContinue;

                const Line       line{ speaker->GetFormID(), a_event->topicInfoFormID, a_event->type.get() == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin, clock::now() };
                std::scoped_lock l(g_lock);
                if (IsConversationPartner(speaker)) {
                    Flush();
                    Send(line);
                } else if (!line.begin && line.speaker == g_lastPartner && line.at - g_lastPartnerAt <= kPartnerGrace) {
                    // The conversation's last line, ending as the menu closes.
                    Send(line);
                    SKSE::log::info("line scripts: sent line {:X} end, just after the conversation with {:X}", line.info, line.speaker);
                } else {
                    // Maybe the line the conversation opens with: sent if it opens soon (Tick), dropped otherwise.
                    Hold(g_held, line);
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // The held lines of the NPC the conversation is now with, in order; the rest are dropped once too old.
            // Under g_lock.
            static void Flush()
            {
                const auto now = clock::now();
                while (!g_held.empty()) {
                    const Line line = g_held.front();
                    g_held.pop_front();
                    if (now - line.at > kPartnerGrace)
                        continue;
                    const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(line.speaker);
                    if (speaker && IsConversationPartner(speaker)) {
                        Send(line);
                        SKSE::log::info("line scripts: sent line {:X} {}, which started as the conversation opened", line.info, line.begin ? "begin" : "end");
                    }
                }
            }
        };
    }

    void Install()
    {
        if (const auto events = RE::ScriptEventSourceHolder::GetSingleton())
            events->AddEventSink<RE::TESTopicInfoEvent>(TopicSink::Get());
    }

    void Apply(std::uint32_t, std::string_view a_message)
    {
        // L|b|speaker|info or L|e|speaker|info
        const auto text = Msg::Body(a_message, Msg::kLineScript);
        if (text.size() < 2 || (text[0] != 'b' && text[0] != 'e') || text[1] != '|')
            return;
        const auto body = text.substr(2);
        const auto bar = body.find('|');
        Line       line{};
        line.begin = text[0] == 'b';
        line.at = clock::now();
        if (bar == std::string_view::npos || !ParseNumber(body.substr(0, bar), line.speaker, 16) || !ParseNumber(body.substr(bar + 1), line.info, 16))
            return;

        // The conversation's first line can come before the party menu shows here: it waits for it (Tick).
        if (!TakesPart() || !g_early.empty()) {
            Hold(g_early, line);
            return;
        }
        Run(line);
    }

    void Tick()
    {
        if (const auto ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(kPartyDialogueMenu))
            g_menuSeen = clock::now();

        const auto now = clock::now();
        // Leader: who the conversation is with, kept fresh for the line that ends just after it.
        {
            std::scoped_lock l(g_lock);
            if (const auto topics = RE::MenuTopicManager::GetSingleton(); topics && topics->menuOpen) {
                if (const auto partner = topics->speaker.get()) {
                    g_lastPartner = partner->GetFormID();
                    g_lastPartnerAt = now;
                }
                if (!g_held.empty())
                    TopicSink::Flush();
            }
            while (!g_held.empty() && now - g_held.front().at > kPartnerGrace)
                g_held.pop_front();
        }

        while (!g_early.empty()) {
            if (now - g_early.front().at > kEarlyLineWait) {
                SKSE::log::info("line scripts: dropped the leader's line {:X}, the party dialogue menu didn't open here", g_early.front().info);
                g_early.pop_front();
                continue;
            }
            if (!TakesPart())
                break;
            Run(g_early.front());
            g_early.pop_front();
        }
    }

    void OnGameUnloaded()
    {
        g_menuSeen = {};
        g_early.clear();
        std::scoped_lock l(g_lock);
        g_held.clear();
        g_lastPartner = {};
    }
}
