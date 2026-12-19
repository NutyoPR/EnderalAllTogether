#include "LineScripts.h"

#include <atomic>
#include <chrono>
#include <format>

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

        // main thread
        clock::time_point g_menuSeen{};

        bool TakesPart()
        {
            return g_menuSeen != clock::time_point{} && clock::now() - g_menuSeen <= kMenuGrace;
        }

        // The NPC this game's player is talking to in the dialogue menu.
        bool IsConversationPartner(const RE::TESObjectREFR* a_speaker)
        {
            const auto topics = RE::MenuTopicManager::GetSingleton();
            if (!topics || !topics->menuOpen || !a_speaker)
                return false;
            const auto partner = topics->speaker.get();
            return partner && partner.get() == a_speaker;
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
                // Only the leader's conversation: scene lines run in every game's own copy of the scene.
                if (!a_event || !Net::IsReferenceSnapshot() || !Net::HasPeersSnapshot())
                    return RE::BSEventNotifyControl::kContinue;
                const auto speaker = a_event->speakerRef.get();
                if (!IsConversationPartner(speaker))
                    return RE::BSEventNotifyControl::kContinue;
                const bool begin = a_event->type.get() == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin;
                Net::Queue(std::format("L|{}|{:X}|{:X}", begin ? 'b' : 'e', speaker->GetFormID(), a_event->topicInfoFormID));
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        if (const auto events = RE::ScriptEventSourceHolder::GetSingleton())
            events->AddEventSink<RE::TESTopicInfoEvent>(TopicSink::Get());
    }

    void Apply(const std::string& a_message)
    {
        // L|b|speaker|info or L|e|speaker|info
        if (a_message.size() < 5 || (a_message[2] != 'b' && a_message[2] != 'e') || a_message[3] != '|')
            return;
        const bool begin = a_message[2] == 'b';
        const auto body = std::string_view(a_message).substr(4);
        const auto bar = body.find('|');
        RE::FormID speakerId = 0, infoId = 0;
        if (bar == std::string_view::npos || !ParseNumber(body.substr(0, bar), speakerId, 16) || !ParseNumber(body.substr(bar + 1), infoId, 16))
            return;
        if (!TakesPart())
            return;
        const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(speakerId);
        const auto info = RE::TESForm::LookupByID<RE::TESTopicInfo>(infoId);
        const auto vm = RE::SkyrimVM::GetSingleton();
        if (!speaker || !info || !vm)
            return;

        // As the engine sends it when a line starts or ends, but to the script engine alone: the other listeners (the
        // voice relay, Skyrim Together, other mods) would take it for a line spoken on this game.
        RE::TESTopicInfoEvent event{};
        event.speakerRef.reset(speaker);
        event.topicInfoFormID = infoId;
        event.type = begin ? RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin : RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
        static_cast<RE::BSTEventSink<RE::TESTopicInfoEvent>*>(vm)->ProcessEvent(&event, nullptr);
        SKSE::log::info("line scripts: ran the leader's line {:X} {} ({:X} speaking)", infoId, begin ? "begin" : "end", speakerId);
    }

    void Tick()
    {
        if (const auto ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(kPartyDialogueMenu))
            g_menuSeen = clock::now();
    }

    void OnGameUnloaded()
    {
        g_menuSeen = {};
    }
}
