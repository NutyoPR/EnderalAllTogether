#include "SharedValues.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <map>
#include <mutex>

#include "Net.h"
#include "Papyrus.h"
#include "Parse.h"

namespace EAT::SharedValues
{
    namespace
    {
        constexpr std::uint32_t kSerializationId = 'EATG';
        constexpr std::uint32_t kRecordValues = 'KVAL';
        constexpr std::uint32_t kRecordLocal = 'LVAL';  // this game's own values, never shared
        constexpr std::uint32_t kRecordLocalVersion = 1;
        constexpr std::uint32_t kRecordVersion = 3;  // 2 (each value with a change stamp, no longer used) and 1 are still read
        constexpr std::size_t   kMaxKeyLength = 100;    // keys fit in one message with room to spare
        constexpr std::uint32_t kMaxSavedValues = 4096;

        std::mutex                          g_lock;
        std::map<std::string, std::int32_t> g_values;
        std::map<std::string, std::int32_t> g_local;  // this save's own values (ClaimCountDelta), never shared

        // This player's tavern game (_SAG_PlayCards_MainScript): while "tg:host" is set, "tg:beat" counts up every few
        // seconds, so the others' games know the table is still taken (they let it go after 20 s without one).
        constexpr auto                        kBeatPeriod = std::chrono::seconds(3);
        std::atomic<bool>                     g_hosting{ false };
        std::chrono::steady_clock::time_point g_nextBeat{};  // main thread
        std::int32_t                          g_beat = 0;    // main thread

        // Party counters ("count:..."): changes travel as differences (KC|), so two players counting at the same moment
        // both count; a whole value (snapshot or K|) only ever raises the counter.
        bool IsCount(std::string_view a_key)
        {
            return a_key.starts_with("count:");
        }

        // Debug values (EATBench, "bench:..."): shared live, never saved, never in the state sent to a joining player.
        bool IsTransient(std::string_view a_key)
        {
            return a_key.starts_with("bench:");
        }

        // Also not saved: a tavern game ("tg:..."), which lives only as long as the session it's played in. Saved, a game
        // running at the time (or a crash during one) came back with the save and was sent to whoever joined later, who
        // got asked to watch a game long over. A game running when someone joins still reaches them (the state sent to
        // a joining player has it, and its heartbeat follows every few seconds).
        bool IsSaved(std::string_view a_key)
        {
            return !IsTransient(a_key) && !a_key.starts_with("tg:");
        }

        // For the log. NPC keys and races hold decimal form IDs, every other line has them in hex.
        std::string Describe(const std::string& a_key, std::int32_t a_value)
        {
            const bool race = a_key.starts_with("npcrace:");
            if (!race && !a_key.starts_with("npcdead:"))
                return std::format("{} = {}", a_key, a_value);
            std::int32_t npc = 0;
            ParseNumber(std::string_view(a_key).substr(a_key.find(':') + 1), npc);
            return std::format("{} (npc {:X}) = {}{}", a_key, static_cast<std::uint32_t>(npc), a_value,
                race ? std::format(" (race {:X})", static_cast<std::uint32_t>(a_value)) : std::string{});
        }

        // A tavern game's heartbeat comes every few seconds, and the bench has its own log.
        bool IsLogged(std::string_view a_key)
        {
            return a_key != "tg:beat" && !IsTransient(a_key);
        }

        bool ValidKey(std::string_view a_key)
        {
            return !a_key.empty() && a_key.size() <= kMaxKeyLength && a_key.find_first_of("|=;@\x1e") == std::string_view::npos;
        }

        // a_join: part of the leader's state for this joining game, not something a party member just did.
        void Announce(const std::string& a_key, std::int32_t a_value, bool a_join = false)
        {
            SKSE::ModCallbackEvent event{ "EnderalAllTogether_Shared", a_key.c_str(), static_cast<float>(a_value), nullptr };
            if (const auto source = SKSE::GetModCallbackEventSource())
                source->SendEvent(&event);
            // Scripts that can't listen for mod events (quest scripts) get it here: EnderalAllTogether.OnShared, or
            // OnSharedJoin for the leader's state (no rewards for what the party collected before).
            Papyrus::Call(a_join ? "OnSharedJoin" : "OnShared", RE::MakeFunctionArguments(RE::BSFixedString(a_key), static_cast<std::int32_t>(a_value)));
        }

        void SetAndQueue(const std::string& a_key, std::int32_t a_value)
        {
            bool changed = false;
            {
                std::scoped_lock l(g_lock);
                const auto [it, added] = g_values.try_emplace(a_key, a_value);
                changed = added || it->second != a_value;
                it->second = a_value;
            }
            if (changed && IsLogged(a_key))
                SKSE::log::info("sharing {}", Describe(a_key, a_value));
            Net::Queue(std::format("{}{}|{}", Msg::kValue, a_key, a_value));
        }

        // ---- Papyrus (EnderalAllTogether.psc) ----
        bool IsLoaded(RE::StaticFunctionTag*)
        {
            return true;  // unbound (plugin missing) returns False, so scripts know to leave things alone
        }

        void ShareValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_value)
        {
            const std::string key(a_key.c_str());
            if (!ValidKey(key))
                return;
            SetAndQueue(key, a_value);
            if (key == "tg:host")
                g_hosting = a_value != 0;  // the first beat follows within kBeatPeriod (Tick)
        }

        std::int32_t AddSharedCount(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_delta)
        {
            const std::string key(a_key.c_str());
            if (!ValidKey(key) || !IsCount(key))
                return 0;
            std::int32_t value = 0;
            {
                std::scoped_lock l(g_lock);
                value = (g_values[key] += a_delta);
                if (a_delta == 0)
                    return value;
            }
            SKSE::log::info("sharing counter {} {:+} -> {}", key, a_delta, value);
            Net::Queue(std::format("{}{}|{}", Msg::kCount, key, a_delta));
            return value;
        }

        // The part of a party counter this game hasn't applied yet, marked applied in the same step (under the lock: two
        // script threads asking at once never both get it).
        std::int32_t ClaimCountDelta(RE::StaticFunctionTag*, RE::BSFixedString a_count, RE::BSFixedString a_applied)
        {
            std::scoped_lock l(g_lock);
            if (!ValidKey(a_applied.c_str()))
                return 0;  // a key the save couldn't read back
            const auto it = g_values.find(a_count.c_str());
            const auto count = it == g_values.end() ? 0 : it->second;
            auto&      applied = g_local[a_applied.c_str()];
            const auto delta = count - applied;
            if (delta <= 0)
                return 0;
            applied = count;
            return delta;
        }

        std::int32_t GetSharedValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_default)
        {
            std::scoped_lock l(g_lock);
            const auto       it = g_values.find(a_key.c_str());
            return it == g_values.end() ? a_default : it->second;
        }

        // ---- save game ----
        // A key in a record: its length, then its bytes.
        void WriteKey(SKSE::SerializationInterface* a_intfc, const std::string& a_key)
        {
            const auto length = static_cast<std::uint32_t>(a_key.size());
            a_intfc->WriteRecordData(length);
            a_intfc->WriteRecordData(a_key.data(), length);
        }

        // False on a damaged record (keep what was read so far).
        bool ReadKey(SKSE::SerializationInterface* a_intfc, std::string& a_key)
        {
            std::uint32_t length = 0;
            if (!a_intfc->ReadRecordData(&length, sizeof(length)) || length == 0 || length > kMaxKeyLength)
                return false;
            a_key.assign(length, '\0');
            return a_intfc->ReadRecordData(a_key.data(), length) == length;
        }

        // A record's entry count, within reason.
        bool ReadCount(SKSE::SerializationInterface* a_intfc, std::uint32_t& a_count)
        {
            return a_intfc->ReadRecordData(&a_count, sizeof(a_count)) && a_count <= kMaxSavedValues;
        }

        // Never more than a load reads back (ReadCount refuses the whole record past kMaxSavedValues): the rest is lost,
        // not everything.
        template <class Map, class Keep>
        bool WriteRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version, const Map& a_values, Keep a_keep)
        {
            if (!a_intfc->OpenRecord(a_type, a_version))
                return false;
            const auto total = static_cast<std::uint32_t>(std::ranges::count_if(a_values, [&](const auto& a_entry) { return a_keep(a_entry.first); }));
            if (total > kMaxSavedValues)
                SKSE::log::error("{} values in record {:X}: only the first {} are saved", total, a_type, kMaxSavedValues);
            const auto count = (std::min)(total, kMaxSavedValues);
            a_intfc->WriteRecordData(count);
            std::uint32_t written = 0;
            for (const auto& [key, value] : a_values) {
                if (!a_keep(key))
                    continue;
                if (written++ == count)
                    break;
                WriteKey(a_intfc, key);
                a_intfc->WriteRecordData(value);
            }
            return true;
        }

        void Save(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(g_lock);
            if (WriteRecord(a_intfc, kRecordValues, kRecordVersion, g_values, IsSaved))
                WriteRecord(a_intfc, kRecordLocal, kRecordLocalVersion, g_local, [](const auto&) { return true; });
        }

        void Load(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(g_lock);
            g_values.clear();
            g_local.clear();
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                std::uint32_t count = 0;
                std::string   key;
                std::int32_t  value = 0;
                if (type == kRecordLocal && version == kRecordLocalVersion) {
                    if (!ReadCount(a_intfc, count))
                        continue;
                    for (std::uint32_t i = 0; i < count; ++i) {
                        if (!ReadKey(a_intfc, key) || !a_intfc->ReadRecordData(&value, sizeof(value)))
                            break;
                        g_local[key] = value;
                    }
                    continue;
                }
                if (type != kRecordValues || version < 1 || version > kRecordVersion || !ReadCount(a_intfc, count))
                    continue;
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::int64_t stamp = 0;  // version 2 only, skipped
                    if (!ReadKey(a_intfc, key) || !a_intfc->ReadRecordData(&value, sizeof(value)))
                        break;
                    if (version == 2 && !a_intfc->ReadRecordData(&stamp, sizeof(stamp)))
                        break;
                    g_values[key] = value;
                }
            }
        }

        void (*g_onRevert)() = nullptr;

        // Called before a save loads (and a new game starts); the main menu goes through OnGameUnloaded instead.
        void Revert(SKSE::SerializationInterface*)
        {
            {
                std::scoped_lock l(g_lock);
                g_values.clear();
                g_local.clear();
            }
            if (g_onRevert)
                g_onRevert();
        }

        // A change, or the leader's state for this joining game (a_join). Scripts hear about a value only when it changes.
        // Party counters only ever go up from a whole value (their changes travel as differences, KC|).
        void Store(std::uint32_t a_sender, std::string_view a_key, std::string_view a_value, bool a_join)
        {
            std::int32_t value = 0;
            if (!ParseNumber(a_value, value) || a_key.empty() || a_key.size() > kMaxKeyLength)
                return;
            const std::string key(a_key);
            std::int32_t      old = 0;
            {
                std::scoped_lock l(g_lock);
                const auto       it = g_values.find(key);
                const bool       known = it != g_values.end();
                old = known ? it->second : 0;
                if (known && (old == value || (IsCount(key) && value < old)))
                    return;
                g_values[key] = value;
            }
            if (IsLogged(key))
                SKSE::log::info("shared {}, was {} (from {}{})", Describe(key, value), old, a_sender, a_join ? ", joining" : "");
            Announce(key, value, a_join);
        }
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        // Thread-safe (values under g_lock, Queue() locked): callable from tasklets, no frame wait per call.
        a_vm->RegisterFunction("IsLoaded", "EnderalAllTogether", IsLoaded, true);
        a_vm->RegisterFunction("ShareValue", "EnderalAllTogether", ShareValue, true);
        a_vm->RegisterFunction("GetSharedValue", "EnderalAllTogether", GetSharedValue, true);
        a_vm->RegisterFunction("AddSharedCount", "EnderalAllTogether", AddSharedCount, true);
        a_vm->RegisterFunction("ClaimCountDelta", "EnderalAllTogether", ClaimCountDelta, true);
        return true;
    }

    void RegisterSerialization(void (*a_onRevert)())
    {
        g_onRevert = a_onRevert;
        const auto serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID(kSerializationId);
        serialization->SetSaveCallback(Save);
        serialization->SetLoadCallback(Load);
        serialization->SetRevertCallback(Revert);
    }

    void Apply(std::uint32_t a_sender, std::string_view a_message)
    {
        // K|key|value  or  KN|key=value;key=value  or  KC|count:key|difference
        if (a_message.starts_with(Msg::kCount)) {
            const auto   body = Msg::Body(a_message, Msg::kCount);
            const auto   bar = body.find('|');
            std::int32_t delta = 0;
            if (bar == std::string_view::npos || !IsCount(body.substr(0, bar)) || bar > kMaxKeyLength)
                return;
            const auto text = body.substr(bar + 1);
            if (!ParseNumber(text, delta) || delta == 0)
                return;
            const std::string key(body.substr(0, bar));
            std::int32_t      value = 0;
            {
                std::scoped_lock l(g_lock);
                value = (g_values[key] += delta);
            }
            SKSE::log::info("shared counter {} {:+} from {} -> {}", key, delta, a_sender, value);
            Announce(key, value);
        } else if (a_message.starts_with(Msg::kValue)) {
            const auto body = Msg::Body(a_message, Msg::kValue);
            const auto bar = body.find('|');
            if (bar != std::string_view::npos)
                Store(a_sender, body.substr(0, bar), body.substr(bar + 1), false);
        } else if (a_message.starts_with(Msg::kValues)) {
            for (const auto item : Split(Msg::Body(a_message, Msg::kValues), ';')) {
                if (const auto eq = item.find('='); eq != std::string_view::npos)
                    Store(a_sender, item.substr(0, eq), item.substr(eq + 1), true);
            }
        }
    }

    void QueueSnapshot(std::uint32_t a_to)
    {
        std::scoped_lock l(g_lock);
        Net::Chunker     chunks(Msg::kValues, a_to);
        for (const auto& [key, value] : g_values)
            if (!IsTransient(key))
                chunks.Add(std::format("{}={};", key, value));
        chunks.Flush();
    }

    void Tick()
    {
        const auto now = std::chrono::steady_clock::now();
        if (!g_hosting) {
            g_nextBeat = now + kBeatPeriod;
            return;
        }
        if (now < g_nextBeat)
            return;
        g_nextBeat = now + kBeatPeriod;
        SetAndQueue("tg:beat", ++g_beat);
    }

    void OnGameUnloaded()
    {
        g_hosting = false;
        // Back on the main menu SKSE doesn't revert (Revert does this before a load): a new game started from there
        // must not begin with the last game's values.
        std::scoped_lock l(g_lock);
        g_values.clear();
        g_local.clear();
    }
}
