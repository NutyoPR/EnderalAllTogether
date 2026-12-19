#include "GlobalSync.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>
#include <vector>

#include "Net.h"
#include "ObjectiveSync.h"
#include "Parse.h"
#include "Party.h"
#include "SceneLog.h"
#include "SharedValues.h"
#include "SyncList.h"
#include "Voice.h"
#include "Work.h"

// Message format (text, one change per message, the leader's state chunked):
//   A|name|delta             add a difference          (relationships, counters)
//   S|name|value             set a value               (choices and flags)
//   M|name|value             keep the higher value     (counted on every machine)
//   N|name=value;...         the leader's state for a joining player (taken as is; counters never go down)
namespace EAT::GlobalSync
{
    namespace
    {
        struct Tracked
        {
            const SyncEntry* entry;
            RE::TESGlobal*   global;
            float            last;  // the value we last saw or set; a difference means a change on this machine
        };

        std::vector<Tracked>                    g_tracked;
        std::unordered_map<std::string, std::size_t> g_byName;  // lower-case name -> index
        bool                                    g_inGame = false;

        // AwaitState: until when this game's own changes wait at most, and when the leader's last state chunk came.
        constexpr auto                          kAwaitAtMost = std::chrono::seconds(10);
        constexpr auto                          kStateQuiet = std::chrono::seconds(2);
        std::chrono::steady_clock::time_point   g_awaitUntil{};
        std::chrono::steady_clock::time_point   g_lastStateChunk{};

        // True while this game's changes wait for the leader's state.
        bool Awaiting()
        {
            if (g_awaitUntil == std::chrono::steady_clock::time_point{})
                return false;
            const auto now = std::chrono::steady_clock::now();
            const bool quiet = g_lastStateChunk != std::chrono::steady_clock::time_point{} && now - g_lastStateChunk >= kStateQuiet;
            if (!quiet && now < g_awaitUntil)
                return true;
            if (quiet)
                SKSE::log::info("party state in: sending this game's changes again");
            else
                SKSE::log::info("no party state after {}s: sending this game's changes again",
                                std::chrono::duration_cast<std::chrono::seconds>(kAwaitAtMost).count());
            g_awaitUntil = {};
            return false;
        }

        std::string Lower(std::string_view a_s)
        {
            std::string s(a_s);
            std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        Tracked* Find(std::string_view a_name)
        {
            const auto it = g_byName.find(Lower(a_name));
            return it == g_byName.end() ? nullptr : &g_tracked[it->second];
        }

        // The leader's state: choices and relationships take its value, counters never go down.
        void ApplySnapshotValue(std::uint32_t a_sender, Tracked& a_t, float a_value)
        {
            const float old = a_t.global->value;
            switch (a_t.entry->mode) {
            case SyncMode::kRelationship:
            case SyncMode::kSet:
                a_t.global->value = a_value;
                break;
            case SyncMode::kCounter:
            case SyncMode::kMax:
                a_t.global->value = (std::max)(old, a_value);
                break;
            }
            if (a_t.global->value != old)
                SKSE::log::info("state from {}: {} {} -> {}", a_sender, a_t.entry->name, old, a_t.global->value);
        }
    }

    void Init()
    {
        std::unordered_map<std::string, RE::TESGlobal*> byEditorId;
        if (const auto data = RE::TESDataHandler::GetSingleton()) {
            for (const auto global : data->GetFormArray<RE::TESGlobal>()) {
                if (const auto id = global ? global->GetFormEditorID() : nullptr; id && *id)
                    byEditorId.emplace(Lower(id), global);
            }
        }
        for (const auto& entry : kSyncList) {
            const auto it = byEditorId.find(Lower(entry.name));
            if (it == byEditorId.end()) {
                SKSE::log::warn("global {} not found, not synced", entry.name);
                continue;
            }
            g_byName.emplace(Lower(entry.name), g_tracked.size());
            g_tracked.push_back({ &entry, it->second, it->second->value });
        }
        SKSE::log::info("{} of {} listed globals found", g_tracked.size(), kSyncList.size());
    }

    void OnGameLoaded()
    {
        for (auto& t : g_tracked)
            t.last = t.global->value;
        g_inGame = true;
    }

    void OnGameUnloaded()
    {
        g_inGame = false;
        g_awaitUntil = {};
        Work::Clear();  // what scripts of the old game queued
        Net::ClearOutbox();
        ObjectiveSync::OnGameUnloaded();
        Party::OnGameUnloaded();
        Voice::OnGameUnloaded();
        SceneLog::OnGameUnloaded();
        SharedValues::OnGameUnloaded();
    }

    bool InGame()
    {
        return g_inGame;
    }

    void AwaitState()
    {
        g_awaitUntil = std::chrono::steady_clock::now() + kAwaitAtMost;
        g_lastStateChunk = {};
    }

    void Poll()
    {
        if (!g_inGame || Awaiting())
            return;  // waiting: last stays, so a change made meanwhile is still found (unless the leader's state replaces it)
        for (auto& t : g_tracked) {
            const float value = t.global->value;
            if (value == t.last || !std::isfinite(value))
                continue;
            switch (t.entry->mode) {
            case SyncMode::kRelationship:
            case SyncMode::kCounter:
                Net::Queue(std::format("A|{}|{}", t.entry->name, value - t.last));
                break;
            case SyncMode::kSet:
                Net::Queue(std::format("S|{}|{}", t.entry->name, value));
                break;
            case SyncMode::kMax:
                Net::Queue(std::format("M|{}|{}", t.entry->name, value));
                break;
            }
            t.last = value;
        }
    }

    void Apply(std::uint32_t a_sender, const std::string& a_message)
    {
        if (!g_inGame || a_message.size() < 2 || a_message[1] != '|')
            return;
        Poll();  // send our own pending changes first, so applying this one doesn't swallow them

        const char kind = a_message[0];
        const std::string_view body = std::string_view(a_message).substr(2);

        if (kind == 'N') {  // part of the leader's state
            g_lastStateChunk = std::chrono::steady_clock::now();
            std::size_t pos = 0;
            while (pos < body.size()) {
                const auto end = (std::min)(body.find(';', pos), body.size());
                const auto item = body.substr(pos, end - pos);
                pos = end + 1;
                const auto eq = item.find('=');
                float      value;
                if (eq == std::string_view::npos || !ParseNumber(item.substr(eq + 1), value))
                    continue;
                if (const auto t = Find(item.substr(0, eq))) {
                    ApplySnapshotValue(a_sender, *t, value);
                    t->last = t->global->value;
                }
            }
            return;
        }

        const auto bar = body.find('|');
        float      value;
        if (bar == std::string_view::npos || !ParseNumber(body.substr(bar + 1), value))
            return;
        const auto t = Find(body.substr(0, bar));
        if (!t)
            return;
        switch (kind) {
        case 'A':
            t->global->value += value;
            break;
        case 'S':
            t->global->value = value;
            break;
        case 'M':
            t->global->value = (std::max)(t->global->value, value);
            break;
        default:
            return;
        }
        t->last = t->global->value;  // our own change detection must not send it back
    }

    void QueueSnapshot(std::uint32_t a_to)
    {
        if (!g_inGame)
            return;
        std::string chunk = "N|";
        for (const auto& t : g_tracked) {
            auto item = std::format("{}={};", t.entry->name, t.global->value);
            if (chunk.size() + item.size() > Net::kMaxMessage) {
                Net::Queue(std::move(chunk), a_to, true);
                chunk = "N|";
            }
            chunk += item;
        }
        if (chunk.size() > 2)
            Net::Queue(std::move(chunk), a_to, true);
    }
}
