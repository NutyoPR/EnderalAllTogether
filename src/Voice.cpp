#include "Voice.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <deque>
#include <format>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

#include "Net.h"
#include "Parse.h"

namespace EAT::Voice
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        // The same line played here moments ago (both games run the scene): don't play the partner's copy too.
        constexpr auto kSameLineWindow = std::chrono::seconds(20);
        // A scene line of the leader's NPC waits this long for this game's own copy of the scene to speak it (it usually
        // runs the scene a moment later) before it plays here. The two games ran the Dust Pit's fight scenes one to two
        // seconds apart (2026-12-21).
        constexpr auto kSceneLineGrace = std::chrono::milliseconds(3000);
        // Subtitles stay at least this long, plus a little per character, when the voice is shorter or missing.
        constexpr auto kMinLine = std::chrono::milliseconds(1500);
        constexpr auto kPerCharacter = std::chrono::milliseconds(60);
        // Lines waiting at most (a burst while this game was loading): the oldest go.
        constexpr std::size_t kMaxQueued = 32;

        struct Line
        {
            RE::FormID        speaker;
            RE::FormID        info;
            std::string       text;
            std::string       voice;
            bool              scene = false;  // a scene line (an NPC's, or a talking activator's in a scene): waits for this game's own copy
            bool              first = true;   // the line's first response; the rest follow it
            clock::time_point notBefore{};
        };

        // Every line this game spoke itself in the last kSameLineWindow, by speaker and topic info: an NPC can speak its
        // next line while the partner's copy of the previous one still waits out kSceneLineGrace.
        std::uint64_t LineKey(RE::FormID a_speaker, RE::FormID a_info)
        {
            return (static_cast<std::uint64_t>(a_speaker) << 32) | a_info;
        }

        std::mutex                                           g_localLock;
        std::unordered_map<std::uint64_t, clock::time_point> g_localLines;
        // The partner's scene lines played here, for the log line that shows when this game's own copy said it again.
        std::unordered_map<std::uint64_t, clock::time_point> g_relayedLines;

        // main thread
        std::deque<Line>    g_queue;
        std::optional<Line> g_current;
        RE::BSSoundHandle   g_sound;
        clock::time_point   g_lineEnds{};
        bool                g_loggedVoicePath = false;

        // References from the game files only: their form IDs are the same on every game (other players and anything
        // spawned at run time are 0xFF......).
        bool IsSharedRef(const RE::TESObjectREFR* a_ref)
        {
            return a_ref && (a_ref->GetFormID() >> 24) != 0xFF;
        }

        bool IsTalkingActivator(const RE::TESObjectREFR* a_ref)
        {
            if (!IsSharedRef(a_ref))
                return false;
            const auto base = a_ref->GetBaseObject();
            return base && base->Is(RE::FormType::TalkingActivator);
        }

        // A line of a scene's dialogue (its topic is a scene topic). A talking activator can't say whether it's in a
        // scene the way an actor can, so the topic tells: the Dust Pit's commentator speaks his fight announcements
        // this way, his remarks on single hits are plain Say lines.
        bool IsSceneLine(const RE::TESTopicInfo* a_info)
        {
            const auto topic = a_info ? a_info->parentTopic : nullptr;
            return topic && topic->data.subtype.get() == RE::DIALOGUE_DATA::Subtype::kScene;
        }

        // An NPC from the game files, not the player.
        RE::Actor* AsSharedNpc(RE::TESObjectREFR* a_ref)
        {
            const auto actor = IsSharedRef(a_ref) ? a_ref->As<RE::Actor>() : nullptr;
            return actor && !actor->IsPlayerRef() ? actor : nullptr;
        }

        // The NPC speaks this line as part of a running scene. Skyrim Together lets every game voice scene lines itself
        // and drops the owner's copy when this game's scene is at or past the same phase, but a copy whose NPC is run by
        // another game often moves past a phase without speaking its line, so the other players heard nothing (Tealor in
        // MQ05's prologue). Lines outside scenes (Say, conversations) reach the others through Skyrim Together.
        bool InScene(RE::Actor* a_actor)
        {
            const auto scene = a_actor ? a_actor->GetCurrentScene() : nullptr;
            return scene && scene->isPlaying;
        }

        // The NPC's voice is playing: its own line here, or the one Skyrim Together played from the owner's game.
        bool IsTalking(RE::Actor* a_actor)
        {
            const auto process = a_actor ? a_actor->GetActorRuntimeData().currentProcess : nullptr;
            const auto high = process ? process->high : nullptr;
            if (!high)
                return false;
            for (auto& handle : high->soundHandles)
                if (handle.IsValid() && handle.IsPlaying())
                    return true;
            return false;
        }

        bool SpokeHereRecently(RE::FormID a_speaker, RE::FormID a_info)
        {
            std::scoped_lock l(g_localLock);
            const auto       it = g_localLines.find(LineKey(a_speaker, a_info));
            return it != g_localLines.end() && clock::now() - it->second < kSameLineWindow;
        }

        // SubtitleManager's show/hide (the ones Skyrim Together hooks for actors' subtitles).
        void ShowSubtitle(RE::TESObjectREFR* a_speaker, const char* a_text)
        {
            using func_t = void (*)(RE::SubtitleManager*, RE::TESObjectREFR*, const char*, bool);
            static REL::Relocation<func_t> func{ RELOCATION_ID(51753, 52626) };
            if (const auto manager = RE::SubtitleManager::GetSingleton(); manager && a_text && *a_text)
                func(manager, a_speaker, a_text, false);
        }

        void HideSubtitle(RE::TESObjectREFR* a_speaker)
        {
            using func_t = void* (*)(RE::SubtitleManager*, RE::TESObjectREFR*);
            static REL::Relocation<func_t> func{ RELOCATION_ID(51754, 52627) };
            if (const auto manager = RE::SubtitleManager::GetSingleton())
                func(manager, a_speaker);
        }

        // The voice file of a response, played from the speaker. Voice files ship as .fuz (voice + lip) or .xwm, and the
        // path may start with "Data\": try what's there.
        bool PlayVoice(RE::TESObjectREFR* a_speaker, const std::string& a_voice)
        {
            const auto audio = RE::BSAudioManager::GetSingleton();
            if (!audio || a_voice.empty())
                return false;
            if (!g_loggedVoicePath) {
                g_loggedVoicePath = true;
                SKSE::log::info("voice relay: first voice path {}", a_voice);
            }
            std::string path = a_voice;
            if (Lower(path).starts_with("data\\") || Lower(path).starts_with("data/"))
                path = path.substr(5);
            std::vector<std::string> candidates{ path };
            const auto               dot = path.find_last_of('.');
            const auto               stem = dot == std::string::npos ? path : path.substr(0, dot);
            for (const auto ext : { ".fuz", ".xwm", ".wav" })
                if (Lower(path) != Lower(stem + ext))
                    candidates.push_back(stem + ext);
            for (const auto& candidate : candidates) {
                RE::BSResource::ID id;
                id.GenerateFromPath(candidate.c_str());
                RE::BSSoundHandle handle;
                audio->GetSoundHandleByFile(handle, id, 128, 1);
                if (!handle.IsValid())
                    continue;
                if (const auto node = a_speaker->Get3D())
                    handle.SetObjectToFollow(node);
                else
                    handle.SetPosition(a_speaker->GetPosition());
                if (handle.Play()) {
                    g_sound = handle;
                    return true;
                }
            }
            SKSE::log::warn("voice relay: could not play {}", a_voice);
            return false;
        }

        void Finish()
        {
            if (!g_current)
                return;
            if (g_sound.IsValid())
                g_sound.Stop();
            g_sound = RE::BSSoundHandle{};
            if (const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(g_current->speaker))
                HideSubtitle(speaker);
            g_current.reset();
        }

        void Start(Line a_line)
        {
            // Decided once per line: its other responses go with the first, so a line isn't half played when the NPC
            // goes quiet (or its 3D loads) between two of them.
            const auto dropRest = [&a_line] {
                std::erase_if(g_queue, [&a_line](const Line& a_other) { return a_other.speaker == a_line.speaker && a_other.info == a_line.info && !a_other.first; });
            };
            const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_line.speaker);
            if (!speaker || !speaker->Get3D()) {  // not loaded here: the partner isn't near it, nothing to hear
                if (a_line.first)
                    dropRest();
                return;
            }
            if (a_line.scene && a_line.first) {
                if (SpokeHereRecently(a_line.speaker, a_line.info)) {
                    dropRest();
                    return;  // this game's scene spoke it: nothing missing
                }
                if (IsTalking(speaker->As<RE::Actor>())) {
                    SKSE::log::info("voice relay: partner's {:X} line {:X} not played, the NPC is talking here", a_line.speaker, a_line.info);
                    dropRest();
                    return;
                }
                SKSE::log::info("voice relay: partner's {:X} line {:X} wasn't spoken here, playing it", a_line.speaker, a_line.info);
                std::scoped_lock l(g_localLock);
                g_relayedLines[LineKey(a_line.speaker, a_line.info)] = clock::now();
            }
            const bool voiced = PlayVoice(speaker, a_line.voice);
            ShowSubtitle(speaker, a_line.text.c_str());
            g_lineEnds = clock::now() + kMinLine + kPerCharacter * static_cast<int>(a_line.text.size());
            if (voiced)
                g_lineEnds = clock::now() + kMinLine;  // the voice decides how long; this is only the minimum
            g_current = std::move(a_line);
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
                if (!a_event || a_event->type.get() != RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin)
                    return RE::BSEventNotifyControl::kContinue;
                const auto speaker = a_event->speakerRef.get();
                const bool activator = IsTalkingActivator(speaker);
                const auto npc = activator ? nullptr : AsSharedNpc(speaker);
                if (!activator && !npc)
                    return RE::BSEventNotifyControl::kContinue;
                const auto key = LineKey(speaker->GetFormID(), a_event->topicInfoFormID);
                {
                    std::scoped_lock l(g_localLock);
                    const auto       now = clock::now();
                    std::erase_if(g_localLines, [now](const auto& a_entry) { return now - a_entry.second >= kSameLineWindow; });
                    g_localLines[key] = now;
                    std::erase_if(g_relayedLines, [now](const auto& a_entry) { return now - a_entry.second >= kSameLineWindow; });
                    if (const auto it = g_relayedLines.find(key); it != g_relayedLines.end())
                        SKSE::log::info("voice relay: {:X} says {:X} here {} ms after the partner's copy played, heard twice", speaker->GetFormID(),
                            a_event->topicInfoFormID, std::chrono::duration_cast<std::chrono::milliseconds>(now - it->second).count());
                }
                // Scene lines (an NPC's, or a talking activator's such as the Dust Pit's commentator): only the leader's
                // game shares them, the one that runs the scenes' NPCs; the others play them when their own copy stays
                // silent. Every game ran the commentator's scene and played the partner's copy at once, so a game a
                // moment behind heard each announcement twice. Other activator lines: every game shares what it hears.
                // An NPC's lines outside scenes aren't shared at all: they reach the others through Skyrim Together.
                const bool sceneLine = activator ? IsSceneLine(RE::TESForm::LookupByID<RE::TESTopicInfo>(a_event->topicInfoFormID)) : InScene(npc);
                const bool share = Net::HasPeersSnapshot() && (sceneLine ? Net::IsReferenceSnapshot() : activator);
                if (share) {
                    if (activator)
                        SKSE::log::info("voice relay: {:X} says {:X}, sharing", speaker->GetFormID(), a_event->topicInfoFormID);
                    Net::Queue(std::format("V|{:X}|{:X}", speaker->GetFormID(), a_event->topicInfoFormID));
                }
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
        // V|speaker|info
        const auto body = std::string_view(a_message).substr(2);
        const auto bar = body.find('|');
        if (bar == std::string_view::npos)
            return;
        RE::FormID speakerId = 0, infoId = 0;
        const auto speakerText = body.substr(0, bar);
        const auto infoText = body.substr(bar + 1);
        if (!ParseNumber(speakerText, speakerId, 16) || !ParseNumber(infoText, infoId, 16))
            return;
        const auto speaker = RE::TESForm::LookupByID<RE::TESObjectREFR>(speakerId);
        const auto info = RE::TESForm::LookupByID<RE::TESTopicInfo>(infoId);
        const bool activator = IsTalkingActivator(speaker);
        const bool actor = !activator && AsSharedNpc(speaker);
        if ((!actor && !activator) || !info || SpokeHereRecently(speakerId, infoId))
            return;
        if (!speaker->Get3D())
            return;
        // An NPC's line comes from the leader only when it's a scene line (see TopicSink); an activator's is checked here.
        const bool scene = actor || IsSceneLine(info);
        const auto notBefore = scene ? clock::now() + kSceneLineGrace : clock::time_point{};
        const auto topic = info->parentTopic;
        if (!topic)  // every line belongs to a topic; a damaged one isn't worth building responses for
            return;
        // Builds the line's responses (text and voice file for this speaker's voice type), like the game does before
        // speaking it, without running anything.
        RE::BSTSmartPointer<RE::DialogueItem> item{ new RE::DialogueItem(topic->ownerQuest, topic, info, speaker) };
        int                                   count = 0;
        for (const auto response : item->responses) {
            if (!response)
                continue;
            g_queue.push_back({ speakerId, infoId, response->text.c_str() ? response->text.c_str() : "",
                response->voice.c_str() ? response->voice.c_str() : "", scene, count == 0, notBefore });
            ++count;
        }
        // Too much waiting (a long load): the oldest lines go, each with all its responses, so no later response plays
        // without its first.
        while (g_queue.size() > kMaxQueued) {
            const auto oldest = g_queue.front();
            g_queue.pop_front();
            while (!g_queue.empty() && !g_queue.front().first && g_queue.front().speaker == oldest.speaker && g_queue.front().info == oldest.info)
                g_queue.pop_front();
        }
        if (!scene)  // scene lines log when they play or why not (Start)
            SKSE::log::info("voice relay: partner's {:X} says {:X} ({} response(s))", speakerId, infoId, count);
    }

    void OnGameUnloaded()
    {
        Finish();  // a line still playing belongs to the old game
        g_queue.clear();
        std::scoped_lock l(g_localLock);
        g_localLines.clear();
        g_relayedLines.clear();
    }

    void Tick()
    {
        if (g_current) {
            // This game started speaking the same line itself (it runs the scene too): let it.
            if (SpokeHereRecently(g_current->speaker, g_current->info)) {
                Finish();
                std::erase_if(g_queue, [](const Line& a_line) { return SpokeHereRecently(a_line.speaker, a_line.info); });
            } else if ((g_sound.IsValid() && g_sound.IsPlaying()) || clock::now() < g_lineEnds) {
                return;
            } else {
                Finish();
            }
        }
        // The first line that's due: a scene line still giving this game's own copy of the scene its chance doesn't hold
        // up an activator's line behind it. Scene lines stay in order among themselves (later ones are due later).
        while (!g_current) {
            const auto now = clock::now();
            const auto due = std::ranges::find_if(g_queue, [now](const Line& a_line) { return a_line.notBefore <= now; });
            if (due == g_queue.end())
                return;
            auto line = std::move(*due);
            g_queue.erase(due);
            Start(std::move(line));
        }
    }
}
