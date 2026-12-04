#include "SharedValues.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <format>
#include <map>
#include <mutex>

#include "GlobalSync.h"
#include "Net.h"

namespace EAT::SharedValues
{
    namespace
    {
        constexpr std::uint32_t kSerializationId = 'EATG';
        constexpr std::uint32_t kRecordValues = 'KVAL';
        constexpr std::uint32_t kRecordLocal = 'LVAL';  // this game's own values, never shared
        constexpr std::uint32_t kRecordLocalVersion = 1;
        constexpr std::uint32_t kRecordVersion = 2;  // 2: each value with its change stamp; 1 is still read
        constexpr std::size_t   kMaxKeyLength = 100;    // keys fit in one message with room to spare
        constexpr std::uint32_t kMaxSavedValues = 4096;

        using clock = std::chrono::steady_clock;
        // A snapshot (KN) is queued as bulk, so single changes (K) overtake it: one that arrives this soon after a
        // change to the same key, made here or received, is older than that change and must not undo it.
        // Check-ups and snapshots are queued as bulk and can take several seconds to drain (more when two are queued close
        // together or urgent traffic goes first), so this is generous while staying well under the 30 s check-up.
        constexpr auto kKeepRecentChange = std::chrono::seconds(15);

        std::mutex                                g_lock;
        std::map<std::string, std::int32_t>      g_values;
        std::map<std::string, clock::time_point> g_changedAt;  // last change per key, not saved
        std::map<std::string, std::int64_t>      g_stamps;     // wall clock of the last change per key, saved; missing = 0
        std::map<std::string, std::int32_t>      g_local;      // SetLocalValue: saved, never shared

        // Party counters ("count:..."): changes travel as differences (KC|), so two players counting at the same moment
        // both count; a whole value (snapshot or K|) only ever raises the counter.
        bool IsCount(std::string_view a_key)
        {
            return a_key.starts_with("count:");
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
            if (const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton()) {
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                vm->DispatchStaticCall("EnderalAllTogether", "OnShared",
                    RE::MakeFunctionArguments(RE::BSFixedString(a_key), static_cast<std::int32_t>(a_value)), callback);
            }
        }

        // ---- Papyrus (EnderalAllTogether.psc) ----
        bool IsLoaded(RE::StaticFunctionTag*)
        {
            return true;  // unbound (plugin missing) returns False, so scripts know to leave things alone
        }

        void ShareValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_value)
        {
            const std::string key(a_key.c_str());
            if (key.empty() || key.size() > kMaxKeyLength || key.find_first_of("|=;@") != std::string::npos)
                return;
            std::int64_t stamp = 0;
            {
                std::scoped_lock l(g_lock);
                // Past the key's last stamp in any case: a partner whose clock runs ahead must not keep this change "older".
                const auto it = g_stamps.find(key);
                stamp = (std::max)(GlobalSync::NowStamp(), it == g_stamps.end() ? 0 : it->second + 1);
                g_values[key] = a_value;
                g_changedAt[key] = clock::now();
                g_stamps[key] = stamp;
            }
            Net::Queue(std::format("K|{}|{}|{}", key, a_value, stamp));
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
                const auto it = g_stamps.find(key);
                g_stamps[key] = (std::max)(GlobalSync::NowStamp(), it == g_stamps.end() ? 0 : it->second + 1);
                g_changedAt[key] = clock::now();
            }
            Net::Queue(std::format("KC|{}|{}", key, a_delta));
            return value;
        }

        void SetLocalValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_value)
        {
            const std::string key(a_key.c_str());
            if (!ValidKey(key))
                return;
            std::scoped_lock l(g_lock);
            g_local[key] = a_value;
        }

        std::int32_t GetLocalValue(RE::StaticFunctionTag*, RE::BSFixedString a_key, std::int32_t a_default)
        {
            std::scoped_lock l(g_lock);
            const auto it = g_local.find(a_key.c_str());
            return it == g_local.end() ? a_default : it->second;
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
        void Save(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(g_lock);
            if (!a_intfc->OpenRecord(kRecordValues, kRecordVersion))
                return;
            const auto count = static_cast<std::uint32_t>(g_values.size());
            a_intfc->WriteRecordData(count);
            for (const auto& [key, value] : g_values) {
                const auto length = static_cast<std::uint32_t>(key.size());
                a_intfc->WriteRecordData(length);
                a_intfc->WriteRecordData(key.data(), length);
                a_intfc->WriteRecordData(value);
                const auto it = g_stamps.find(key);
                const std::int64_t stamp = it == g_stamps.end() ? 0 : it->second;
                a_intfc->WriteRecordData(stamp);
            }
            GlobalSync::SaveStamps(a_intfc);
            if (!a_intfc->OpenRecord(kRecordLocal, kRecordLocalVersion))
                return;
            a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_local.size()));
            for (const auto& [key, value] : g_local) {
                const auto length = static_cast<std::uint32_t>(key.size());
                a_intfc->WriteRecordData(length);
                a_intfc->WriteRecordData(key.data(), length);
                a_intfc->WriteRecordData(value);
            }
        }

        void Load(SKSE::SerializationInterface* a_intfc)
        {
            std::scoped_lock l(g_lock);
            g_values.clear();
            g_changedAt.clear();  // Revert normally did this already; a loaded save never inherits older timestamps
            g_stamps.clear();
            g_local.clear();
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == GlobalSync::kRecordStamps) {
                    GlobalSync::LoadStamps(a_intfc, version);
                    continue;
                }
                if (type == kRecordLocal && version == kRecordLocalVersion) {
                    std::uint32_t count = 0;
                    if (!a_intfc->ReadRecordData(&count, sizeof(count)) || count > kMaxSavedValues)
                        continue;
                    for (std::uint32_t i = 0; i < count; ++i) {
                        std::uint32_t keyLength = 0;
                        if (!a_intfc->ReadRecordData(&keyLength, sizeof(keyLength)) || keyLength == 0 || keyLength > kMaxKeyLength)
                            break;
                        std::string  key(keyLength, '\0');
                        std::int32_t value = 0;
                        if (a_intfc->ReadRecordData(key.data(), keyLength) != keyLength || !a_intfc->ReadRecordData(&value, sizeof(value)))
                            break;
                        g_local[key] = value;
                    }
                    continue;
                }
                if (type != kRecordValues || version < 1 || version > kRecordVersion)
                    continue;
                std::uint32_t count = 0;
                if (!a_intfc->ReadRecordData(&count, sizeof(count)) || count > kMaxSavedValues)
                    continue;
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::uint32_t keyLength = 0;
                    if (!a_intfc->ReadRecordData(&keyLength, sizeof(keyLength)) || keyLength == 0 || keyLength > kMaxKeyLength)
                        break;  // damaged record: keep what was read so far
                    std::string key(keyLength, '\0');
                    std::int32_t value = 0;
                    std::int64_t stamp = 0;
                    if (a_intfc->ReadRecordData(key.data(), keyLength) != keyLength || !a_intfc->ReadRecordData(&value, sizeof(value)))
                        break;
                    if (version >= 2 && !a_intfc->ReadRecordData(&stamp, sizeof(stamp)))
                        break;
                    g_values[key] = value;
                    if (stamp)
                        g_stamps[key] = stamp;
                }
            }
        }

        // Called before a save loads and when returning to the main menu.
        void Revert(SKSE::SerializationInterface*)
        {
            {
                std::scoped_lock l(g_lock);
                g_values.clear();
                g_changedAt.clear();
                g_stamps.clear();
                g_local.clear();
            }
            GlobalSync::ClearStamps();
            GlobalSync::OnGameUnloaded();
        }

        // "value", "value@stamp" (snapshot) or "value|stamp" (single change); stamp 0 when missing.
        bool ParseValue(std::string_view a_text, char a_separator, std::int32_t& a_value, std::int64_t& a_stamp)
        {
            a_stamp = 0;
            if (const auto at = a_text.find(a_separator); at != std::string_view::npos) {
                const auto s = a_text.substr(at + 1);
                const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), a_stamp);
                if (error != std::errc{} || end != s.data() + s.size() || a_stamp < 0)
                    return false;
                a_text = a_text.substr(0, at);
            }
            const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), a_value);
            return error == std::errc{} && end == a_text.data() + a_text.size();
        }

        // Scripts hear about a value only when it changes: snapshots repeat every value every 30 seconds, and replaying
        // them would rerun OnShared (bounty journals, pages, stones) for nothing.
        // Newest change wins: a value (snapshot or single change) older than this game's change of the key is ignored,
        // and a snapshot sender with an older value gets ours back. Without stamps on either side: the old rule.
        void Store(std::uint32_t a_sender, std::string_view a_key, std::string_view a_value, bool a_fromSnapshot)
        {
            std::int32_t value = 0;
            std::int64_t stamp = 0;
            if (!ParseValue(a_value, a_fromSnapshot ? '@' : '|', value, stamp) || a_key.empty() || a_key.size() > kMaxKeyLength)
                return;
            const std::string key(a_key);
            if (IsCount(key)) {  // a whole counter value only ever raises ours; a lower one gets ours back
                std::int32_t ours = 0;
                {
                    std::scoped_lock l(g_lock);
                    const auto it = g_values.find(key);
                    ours = it == g_values.end() ? 0 : it->second;
                    if (value <= ours) {
                        if (value < ours)
                            Net::Queue(std::format("K|{}|{}|{}", key, ours, g_stamps[key]), a_sender);
                        return;
                    }
                    g_values[key] = value;
                    g_stamps[key] = (std::max)(g_stamps[key], stamp ? stamp : GlobalSync::NowStamp());
                }
                SKSE::log::info("shared counter {} {} -> {} (from {})", key, ours, value, a_sender);
                Announce(key, value);
                return;
            }
            {
                std::scoped_lock l(g_lock);
                const auto now = clock::now();
                const auto stampIt = g_stamps.find(key);
                const std::int64_t ours = stampIt == g_stamps.end() ? 0 : stampIt->second;
                const auto valueIt = g_values.find(key);
                // An unstamped value (stamp 0: an older save) is older than any stamped one, like in GlobalSync.
                if (stamp < ours) {
                    if (a_fromSnapshot && valueIt != g_values.end() && valueIt->second != value) {
                        SKSE::log::info("snapshot from {}: kept shared {} = {} (changed {} ms later than their {})", a_sender, key,
                            valueIt->second, ours - stamp, value);
                        Net::Queue(std::format("K|{}|{}|{}", key, valueIt->second, ours), a_sender);
                    }
                    return;
                }
                if (a_fromSnapshot) {
                    if (const auto it = g_changedAt.find(key); stamp == ours && it != g_changedAt.end() && now - it->second < kKeepRecentChange)
                        return;
                } else {
                    g_changedAt[key] = now;
                }
                if (stamp || !a_fromSnapshot)
                    g_stamps[key] = (std::max)(ours, stamp ? stamp : GlobalSync::NowStamp());
                if (valueIt != g_values.end()) {
                    if (valueIt->second == value)
                        return;
                    if (a_fromSnapshot)
                        SKSE::log::info("snapshot from {}: shared {} {} -> {} (their change stamp {}, ours {})", a_sender, key,
                            valueIt->second, value, stamp, ours);
                    valueIt->second = value;
                } else {
                    g_values.emplace(key, value);
                }
            }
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
        a_vm->RegisterFunction("SetLocalValue", "EnderalAllTogether", SetLocalValue, true);
        a_vm->RegisterFunction("GetLocalValue", "EnderalAllTogether", GetLocalValue, true);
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
        // K|key|value|stamp  or  KN|key=value@stamp;key=value@stamp  or  KC|count:key|difference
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
                g_stamps[key] = (std::max)(g_stamps[key], GlobalSync::NowStamp());
                g_changedAt[key] = clock::now();
            }
            SKSE::log::info("shared counter {} {:+} from {} -> {}", key, delta, a_sender, value);
            Announce(key, value);
        } else if (a_message.starts_with("K|")) {
            const std::string_view body = std::string_view(a_message).substr(2);
            const auto             bar = body.find('|');
            if (bar != std::string_view::npos)
                Store(a_sender, body.substr(0, bar), body.substr(bar + 1), false);
        } else if (a_message.starts_with("KN|")) {
            const std::string_view body = std::string_view(a_message).substr(3);
            std::size_t            pos = 0;
            while (pos < body.size()) {
                const auto end = (std::min)(body.find(';', pos), body.size());
                const auto item = body.substr(pos, end - pos);
                pos = end + 1;
                if (const auto eq = item.find('='); eq != std::string_view::npos)
                    Store(a_sender, item.substr(0, eq), item.substr(eq + 1), true);
            }
        }
    }

    void QueueSnapshot(std::uint32_t a_to)
    {
        std::scoped_lock l(g_lock);
        std::string chunk = "KN|";
        for (const auto& [key, value] : g_values) {
            const auto it = g_stamps.find(key);
            auto item = std::format("{}={}@{};", key, value, it == g_stamps.end() ? 0 : it->second);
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
