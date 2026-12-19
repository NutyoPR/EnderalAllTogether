#include "Keys.h"

#include <format>
#include <fstream>
#include <string>
#include <string_view>

#include "GlobalSync.h"
#include "Papyrus.h"
#include "Parse.h"
#include "Party.h"

namespace EAT::Keys
{
    namespace
    {
        constexpr const char* kIniPath = "Data/SKSE/Plugins/EnderalAllTogether.ini";

        std::uint32_t g_unstuckKey = 207;  // End
        std::uint32_t g_benchKey = 0;      // [Debug] iBenchRunKey: runs EATBench.Run, 0 = off

        std::string_view Trim(std::string_view a_s)
        {
            const auto b = a_s.find_first_not_of(" \t\r");
            const auto e = a_s.find_last_not_of(" \t\r");
            return b == std::string_view::npos ? std::string_view{} : a_s.substr(b, e - b + 1);
        }

        // Every "name=value" line of the ini; sections are only for people reading it. A comment (from ; or #) can
        // follow the value on the same line.
        void Load()
        {
            std::ifstream ini(kIniPath);
            std::string   line;
            while (std::getline(ini, line)) {
                if (const auto comment = line.find_first_of(";#"); comment != std::string::npos)
                    line.erase(comment);
                const auto eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                const auto    name = Trim(std::string_view(line).substr(0, eq));
                const auto    value = Trim(std::string_view(line).substr(eq + 1));
                std::uint32_t key = 0;
                if (!ParseNumber(value, key) || key >= 256) {
                    SKSE::log::warn("ini: {} = \"{}\" isn't a key code (0-255), ignored", name, value);
                    continue;
                }
                if (name == "iUnstuckKey" && key > 0)
                    g_unstuckKey = key;
                else if (name == "iBenchRunKey")
                    g_benchKey = key;
            }
            SKSE::log::info("unstuck key: {}{}", g_unstuckKey, g_benchKey ? std::format(", bench key: {}", g_benchKey) : std::string{});
        }

        // Only while the game itself has your input: any menu, text field or chat window takes it.
        bool InGameplay()
        {
            const auto controls = RE::ControlMap::GetSingleton();
            if (!controls)
                return false;
            const auto& data = controls->GetRuntimeData();
            return data.textEntryCount == 0 && !data.contextPriorityStack.empty() &&
                   data.contextPriorityStack.back() == RE::UserEvents::INPUT_CONTEXT_ID::kGameplay;
        }

        class InputSink : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            static InputSink* Get()
            {
                static InputSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                for (auto event = a_event ? *a_event : nullptr; event; event = event->next) {
                    const auto button = event->AsButtonEvent();
                    if (!button || !button->IsDown() || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard)
                        continue;
                    const auto key = button->GetIDCode();
                    if ((key != g_unstuckKey && key != g_benchKey) || key == 0)
                        continue;
                    if (!GlobalSync::InGame() || !InGameplay())  // menus, chat, console, main menu, loading
                        continue;
                    if (key == g_unstuckKey) {
                        SKSE::log::info("unstuck key pressed");
                        Party::Unstuck();
                    } else {
                        // The debug script isn't part of a normal install: a missing script only logs a Papyrus error.
                        SKSE::log::info("bench key: EATBench.Run");
                        Papyrus::CallGlobal("EATBench", "Run", RE::MakeFunctionArguments(static_cast<std::int32_t>(2000)));
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        Load();
        if (const auto input = RE::BSInputDeviceManager::GetSingleton())
            input->AddEventSink(InputSink::Get());
    }
}
