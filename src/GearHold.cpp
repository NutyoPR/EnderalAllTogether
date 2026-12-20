#include "GearHold.h"

#include "Papyrus.h"

#include <chrono>

namespace EAT::GearHold
{
    namespace
    {
        using namespace std::chrono;
        using namespace std::chrono_literals;

        constexpr RE::FormID kMQ05 = 0x0002EBA3;              // _00E_MQ05_TheOrdeal
        constexpr RE::FormID kMQ06 = 0x0002EBA4;
        constexpr RE::FormID kMQ05Chest = 0x0003BE55;         // MQ05ContainerREF
        constexpr RE::FormID kHoldLocal = 0x820;              // _EAT_GearHoldREF in EnderalAllTogether.esp
        constexpr std::uint16_t kMQ05StripStage = 90;         // PlayerDrinksPotion
        constexpr std::uint16_t kMQ06AfterCalia = 25;         // the lowest of her conversation's end stages
        constexpr auto kPeriod = 1s;
        constexpr auto kAfterCall = 5s;                       // the script's move takes a moment: don't ask again meanwhile
        constexpr const char* kPartyDialogueMenu = "STR Party Dialogue Menu";

        steady_clock::time_point g_next{};
        // What was last logged about a skip, so each is logged once when it starts.
        int g_lastSkip = 0;

        void LogSkipOnce(int a_reason, const char* a_text, std::size_t a_count)
        {
            if (g_lastSkip == a_reason)
                return;
            g_lastSkip = a_reason;
            SKSE::log::info("gear hold: {} ({} items)", a_text, a_count);
        }

        std::size_t ItemCount(RE::TESObjectREFR* a_ref)
        {
            std::size_t count = 0;
            for (const auto& [item, data] : a_ref->GetInventory())
                if (data.first > 0)
                    count += static_cast<std::size_t>(data.first);
            return count;
        }

        bool PlayerInControl()
        {
            const auto ui = RE::UI::GetSingleton();
            if (!ui || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(kPartyDialogueMenu))
                return false;
            const auto controls = RE::ControlMap::GetSingleton();
            return controls && controls->IsMovementControlsEnabled();
        }
    }

    void Tick()
    {
        const auto now = steady_clock::now();
        if (now < g_next)
            return;
        g_next = now + kPeriod;

        const auto mq05 = RE::TESForm::LookupByID<RE::TESQuest>(kMQ05);
        const auto mq06 = RE::TESForm::LookupByID<RE::TESQuest>(kMQ06);
        const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(kMQ05Chest);
        const auto handler = RE::TESDataHandler::GetSingleton();
        const auto hold = handler ? handler->LookupForm<RE::TESObjectREFR>(kHoldLocal, "EnderalAllTogether.esp") : nullptr;
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!mq05 || !mq06 || !chest || !hold || !player) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                SKSE::log::warn("gear hold: off, a form is missing (MQ05 {}, MQ06 {}, chest {}, hold {}, player {})", mq05 != nullptr, mq06 != nullptr,
                    chest != nullptr, hold != nullptr, player != nullptr);
            }
            return;
        }

        if (mq06->GetCurrentStageID() >= kMQ06AfterCalia) {
            if (!PlayerInControl())
                return;
            if (const auto count = ItemCount(hold); count > 0) {
                SKSE::log::info("gear hold: spoken to Calia (MQ06 stage {}), giving back {} items", mq06->GetCurrentStageID(), count);
                Papyrus::Call("ReturnHeldGear", RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(hold)));
                g_next = now + kAfterCall;
            }
            return;
        }

        // Before anyone can enter the chest's cell: Skyrim Together would replace this game's copy with the server's.
        if (mq05->GetCurrentStageID() < kMQ05StripStage)
            return;
        if (player->GetParentCell() == chest->GetParentCell()) {
            if (const auto count = ItemCount(chest); count > 0)
                LogSkipOnce(1, "MQ05's chest has items, left alone while this player is in its cell (Skyrim Together syncs it there)", count);
            return;
        }
        if (const auto count = ItemCount(chest); count > 0) {
            SKSE::log::info("gear hold: MQ05's chest has {} items of this game's player, holding them until Calia", count);
            Papyrus::Call("HoldGear", RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(chest), static_cast<RE::TESObjectREFR*>(hold)));
            g_next = now + kAfterCall;
        }
    }
}
