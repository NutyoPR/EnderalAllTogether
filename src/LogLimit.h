#pragma once

#include <chrono>
#include <cstdint>
#include <format>
#include <mutex>
#include <unordered_map>

// Keeps one form that changes nonstop (Enderal's chatting novices restart their quest several times per second) from
// burying the rest of the log: past a limit its lines are only counted, and the count is written instead.
namespace EAT
{
    class LogLimit
    {
    public:
        LogLimit(const char* a_what, std::uint32_t a_limit) : m_what(a_what), m_limit(a_limit) {}

        // Any thread. False: leave this line out.
        bool Allow(std::uint32_t a_id)
        {
            std::scoped_lock l(m_lock);
            const auto       now = clock::now();
            auto&            entry = m_entries[a_id];
            if (now - entry.since >= kPeriod)
                Renew(a_id, entry, now);
            if (entry.written < (entry.muted ? kMutedLimit : m_limit)) {
                ++entry.written;
                return true;
            }
            ++entry.skipped;
            return false;
        }

        // Main thread, now and then: writes the counts of what went quiet.
        void Flush()
        {
            std::scoped_lock l(m_lock);
            const auto       now = clock::now();
            for (auto it = m_entries.begin(); it != m_entries.end();) {
                if (now - it->second.since < kPeriod) {
                    ++it;
                } else if (it->second.skipped) {
                    Renew(it->first, it->second, now);
                    ++it;
                } else {
                    it = m_entries.erase(it);
                }
            }
        }

    private:
        using clock = std::chrono::steady_clock;

        static constexpr auto          kPeriod = std::chrono::seconds(30);
        static constexpr std::uint32_t kMutedLimit = 2;  // still flooding: only a sample

        struct Entry
        {
            clock::time_point since = clock::now();
            std::uint32_t     written = 0;
            std::uint32_t     skipped = 0;
            bool              muted = false;
        };

        void Renew(std::uint32_t a_id, Entry& a_entry, clock::time_point a_now)
        {
            if (a_entry.skipped)
                SKSE::log::info("{} {:X}: {} more lines in {} s left out", m_what, a_id, a_entry.skipped,
                    std::chrono::duration_cast<std::chrono::seconds>(a_now - a_entry.since).count());
            a_entry = Entry{ a_now, 0, 0, a_entry.skipped > 0 };
        }

        const char*                              m_what;
        std::uint32_t                            m_limit;
        std::mutex                               m_lock;
        std::unordered_map<std::uint32_t, Entry> m_entries;
    };
}
