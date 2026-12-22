#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

// Calling Papyrus from the plugin. The call is queued in the script engine and runs on a script thread; nothing waits
// for it. Main thread (or any thread the VM allows dispatching from).
namespace EAT::Papyrus
{
    inline constexpr const char* kScript = "EnderalAllTogether";

    // Watchdog: how often the plugin calls each Papyrus function. A call that runs away (a loop re-applying the same state,
    // the same objectives over and over) shows in the log within a minute instead of as a slow script engine.
    namespace Detail
    {
        inline std::mutex                                     g_countLock;
        inline std::unordered_map<std::string, std::uint32_t> g_counts;
        inline std::chrono::steady_clock::time_point          g_countSince = std::chrono::steady_clock::now();
        inline constexpr std::uint32_t                        kCallsPerMinute = 100;  // more than this from one function: logged
    }

    // Logs the functions called more than kCallsPerMinute times in the last minute, then starts counting again. Cheap
    // when the minute isn't over. Main thread (Tick).
    inline void CheckCallRates()
    {
        const auto       now = std::chrono::steady_clock::now();
        std::scoped_lock l(Detail::g_countLock);
        const auto       elapsed = now - Detail::g_countSince;
        if (elapsed < std::chrono::minutes(1))
            return;
        const auto seconds = std::chrono::duration<float>(elapsed).count();
        for (const auto& [function, count] : Detail::g_counts)
            if (count > Detail::kCallsPerMinute * seconds / 60.0f)
                SKSE::log::warn("watchdog: the plugin called Papyrus {} {} times in {:.0f} s", function, count, seconds);
        Detail::g_counts.clear();
        Detail::g_countSince = now;
    }

    // A global function of a_script. Takes ownership of a_args (RE::MakeFunctionArguments).
    inline void CallGlobal(const char* a_script, const char* a_function, RE::BSScript::IFunctionArguments* a_args)
    {
        {
            std::scoped_lock l(Detail::g_countLock);
            ++Detail::g_counts[std::string(a_script) + "." + a_function];
        }
        const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm) {
            delete a_args;
            return;
        }
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        vm->DispatchStaticCall(a_script, a_function, a_args, callback);
    }

    // A global function of EnderalAllTogether.psc.
    inline void Call(const char* a_function, RE::BSScript::IFunctionArguments* a_args)
    {
        CallGlobal(kScript, a_function, a_args);
    }
}
