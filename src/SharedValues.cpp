#include "SharedValues.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <map>
#include <mutex>

#include "GlobalSync.h"
#include "Net.h"
#include "Papyrus.h"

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

        bool ValidKey(const std::string& a_key)
        {
            return !a_key.empty() && a_key.size() <= kMaxKeyLength && a_key.find_first_of("|=;@") == std::string::npos;
        }

        void Announce(const std::string& a_key, std::int32_t a_value)
        {
            SKSE::ModCallbackEvent event{ "EnderalAllTogether_Shared", a_key.c_str(), static_cast<float>(a_value), nullptr };
            if (const auto source = SKSE::GetModCallbackEventSource())
                source->SendEvent(&event);
            // Scripts that can't listen for mod events (quest scripts) get it here: EnderalAllTogether.OnShared.
            Papyrus::Call("OnShared", RE::MakeFunctionArguments(RE::BSFixedString(a_key), static_cast<std::int32_t>(a_value)));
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
            {
                std::scoped_lock l(g_lock);
                g_values[key] = a_value;
            }
            Net::Queue(std::format("K|{}|{}", key, a_value));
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
            Net::Queue(std::format("KC|{}|{}", key, a_delta));
            return value;
        }

        // The part of a party counter this game hasn't applied yet, marked applied in the same step (under the lock: two
        // script threads asking at once never both get it).
        std::int32_t ClaimCountDelta(RE::StaticFunctionTag*, RE::BSFixedString a_count, RE::BSFixedString a_applied)
        {
            std::scoped_lock l(g_lock);
            const auto   it = g_values.find(a_count.c_str());
            const auto   count = it == g_values.end() ? 0 : it->second;
            auto&        applied = g_local[a_applied.c_str()];
            const auto   delta = count - applied;
            if (delta <= 0)
                return 0;
            applied = count;
            return delta;
        }

        std::int32_t GetSharedValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_default)
        {
            std::scoped_lock l(g_lock);
            const auto it = g_values.find(a_key.c_str());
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

        void Save(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(g_lock);
            if (!a_intfc->OpenRecord(kRecordValues, kRecordVersion))
                return;
            const auto count = static_cast<std::uint32_t>(std::ranges::count_if(g_values, [](const auto& a_entry) { return !IsTransient(a_entry.first); }));
            a_intfc->WriteRecordData(count);
            for (const auto& [key, value] : g_values) {
                if (IsTransient(key))
                    continue;
                WriteKey(a_intfc, key);
                a_intfc->WriteRecordData(value);
            }
            if (!a_intfc->OpenRecord(kRecordLocal, kRecordLocalVersion))
                return;
            a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_local.size()));
            for (const auto& [key, value] : g_local) {
                WriteKey(a_intfc, key);
                a_intfc->WriteRecordData(value);
            }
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

        // Called before a save loads and when returning to the main menu.
        void Revert(SKSE::SerializationInterface*)
        {
            {
                std::scoped_lock l(g_lock);
                g_values.clear();
                g_local.clear();
            }
            GlobalSync::OnGameUnloaded();
        }

        bool ParseValue(std::string_view a_text, std::int32_t& a_value)
        {
            const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), a_value);
            return error == std::errc{} && end == a_text.data() + a_text.size();
        }

        // A change, or the leader's state for this joining game. Scripts hear about a value only when it changes. Party
        // counters only ever go up from a whole value (their changes travel as differences, KC|).
        void Store(std::uint32_t a_sender, std::string_view a_key, std::string_view a_value)
        {
            std::int32_t value = 0;
            if (!ParseValue(a_value, value) || a_key.empty() || a_key.size() > kMaxKeyLength)
                return;
            const std::string key(a_key);
            std::int32_t      old = 0;
            {
                std::scoped_lock l(g_lock);
                const auto it = g_values.find(key);
                const bool known = it != g_values.end();
                old = known ? it->second : 0;
                if (known && (old == value || (IsCount(key) && value < old)))
                    return;
                g_values[key] = value;
            }
            SKSE::log::info("shared {} {} -> {} (from {})", key, old, value, a_sender);
            Announce(key, value);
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

    void RegisterSerialization()
    {
        const auto serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID(kSerializationId);
        serialization->SetSaveCallback(Save);
        serialization->SetLoadCallback(Load);
        serialization->SetRevertCallback(Revert);
    }

    void Apply(std::uint32_t a_sender, const std::string& a_message)
    {
        // K|key|value  or  KN|key=value;key=value  or  KC|count:key|difference
        if (a_message.starts_with("KC|")) {
            const std::string_view body = std::string_view(a_message).substr(3);
            const auto             bar = body.find('|');
            std::int32_t           delta = 0;
            if (bar == std::string_view::npos || !IsCount(body.substr(0, bar)) || bar > kMaxKeyLength)
                return;
            const auto text = body.substr(bar + 1);
            if (std::from_chars(text.data(), text.data() + text.size(), delta).ec != std::errc{} || delta == 0)
                return;
            const std::string key(body.substr(0, bar));
            std::int32_t      value = 0;
            {
                std::scoped_lock l(g_lock);
                value = (g_values[key] += delta);
            }
            SKSE::log::info("shared counter {} {:+} from {} -> {}", key, delta, a_sender, value);
            Announce(key, value);
        } else if (a_message.starts_with("K|")) {
            const std::string_view body = std::string_view(a_message).substr(2);
            const auto             bar = body.find('|');
            if (bar != std::string_view::npos)
                Store(a_sender, body.substr(0, bar), body.substr(bar + 1));
        } else if (a_message.starts_with("KN|")) {
            const std::string_view body = std::string_view(a_message).substr(3);
            std::size_t            pos = 0;
            while (pos < body.size()) {
                const auto end = (std::min)(body.find(';', pos), body.size());
                const auto item = body.substr(pos, end - pos);
                pos = end + 1;
                if (const auto eq = item.find('='); eq != std::string_view::npos)
                    Store(a_sender, item.substr(0, eq), item.substr(eq + 1));
            }
        }
    }

    void QueueSnapshot(std::uint32_t a_to)
    {
        std::scoped_lock l(g_lock);
        std::string chunk = "KN|";
        for (const auto& [key, value] : g_values) {
            if (IsTransient(key))
                continue;
            auto item = std::format("{}={};", key, value);
            if (chunk.size() + item.size() > Net::kMaxMessage) {
                Net::Queue(std::move(chunk), a_to, true);
                chunk = "KN|";
            }
            chunk += item;
        }
        if (chunk.size() > 3)
            Net::Queue(std::move(chunk), a_to, true);
    }
}
