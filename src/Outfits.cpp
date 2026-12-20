#include "Outfits.h"

#include <chrono>
#include <cstring>
#include <format>
#include <unordered_map>

#include "Net.h"
#include "Parse.h"

namespace EAT::Outfits
{
    namespace
    {
        // A member's request for an NPC whose outfit this game changed itself this recently is that change seen late
        // (both games ran the script) or an older one: ignored, so it can't undo a newer change.
        constexpr std::int64_t kOwnChangeHoldMs = 10000;

        std::unordered_map<RE::FormID, std::int64_t> g_changedAt;  // leader's game, main thread

        std::int64_t NowMs()
        {
            using namespace std::chrono;
            return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        }

        std::string Message(const RE::Actor* a_actor, const RE::BGSOutfit* a_outfit, bool a_sleep)
        {
            return std::format("F|{:X}|{:X}|{}", a_actor->GetFormID(), a_outfit->GetFormID(), a_sleep ? 1 : 0);
        }

        // Only forms every game has under the same ID can be named to the others.
        bool Shareable(const RE::TESForm* a_form)
        {
            return (a_form->GetFormID() >> 24) != 0xFF;
        }

        RE::BGSOutfit* Current(const RE::TESNPC* a_npc, bool a_sleep)
        {
            return a_sleep ? a_npc->sleepOutfit : a_npc->defaultOutfit;
        }

        // The NPC's outfit record only, which the save keeps. False when it already was a_outfit.
        bool SetRecord(RE::TESNPC* a_npc, RE::BGSOutfit* a_outfit, bool a_sleep)
        {
            if (Current(a_npc, a_sleep) == a_outfit)
                return false;
            if (a_sleep)
                a_npc->SetSleepOutfit(a_outfit);
            else
                a_npc->SetDefaultOutfit(a_outfit);
            return true;
        }

        // Skyrim's own test (InventoryChanges::InitOutfitItems): the actor has a_object as an item of a_outfit.
        bool HasOutfitItem(RE::Actor* a_actor, const RE::TESBoundObject* a_object, RE::FormID a_outfit)
        {
            const auto changes = a_actor->GetInventoryChanges(true);  // never builds the inventory, see ChangeHere
            if (!changes || !changes->entryList)
                return false;
            for (const auto entry : *changes->entryList) {
                if (!entry || entry->object != a_object || !entry->extraLists)
                    continue;
                for (const auto list : *entry->extraLists) {
                    const auto tag = list ? list->GetByType<RE::ExtraOutfitItem>() : nullptr;
                    if (tag && tag->id == a_outfit)
                        return true;
                }
            }
            return false;
        }

        // A new, empty extra data list. Not `new RE::ExtraDataList`: in a build for every runtime CommonLib's class has no
        // members (its accessors find them at the runtime's offsets), so it would get a few bytes and the game's
        // constructor would write the whole list past them. The game's own size: 0x18 before 1.6.629, 0x20 since (the
        // base list got a vtable). The leader's game crashed on Calia's next load from that (2026-12-21).
        RE::ExtraDataList* NewExtraList()
        {
            const std::size_t size = REL::Module::IsAtLeast(SKSE::RUNTIME_SSE_1_6_629) ? 0x20 : 0x18;
            const auto        memory = RE::malloc(size);
            if (!memory)
                return nullptr;
            std::memset(memory, 0, size);
            using Ctor = void(void*);
            static REL::Relocation<Ctor> ctor{ RELOCATION_ID(11437, 11583) };  // the game's ExtraDataList constructor
            ctor(memory);
            return static_cast<RE::ExtraDataList*>(memory);
        }

        // Puts an item of a_outfit into the actor's inventory through AddObjectToContainer, which Skyrim Together sends
        // to the other games. Marked as the outfit's, like Skyrim's own, so the next outfit change takes it away again.
        void AddOutfitItem(RE::Actor* a_actor, RE::TESForm* a_form, std::int32_t a_count, const RE::BGSOutfit* a_outfit)
        {
            if (!a_form || !a_form->IsBoundObject() || a_count <= 0)
                return;
            const auto object = static_cast<RE::TESBoundObject*>(a_form);
            if (HasOutfitItem(a_actor, object, a_outfit->GetFormID()))
                return;
            const auto list = NewExtraList();
            const auto tag = list ? RE::BSExtraData::Create<RE::ExtraOutfitItem>() : nullptr;
            if (!tag) {
                SKSE::log::warn("outfit item {:X}: out of memory, left to the game", object->GetFormID());
                return;
            }
            tag->id = a_outfit->GetFormID();
            list->Add(tag);
            a_actor->AddObjectToContainer(object, list, a_count, nullptr);
        }

        void AddOutfitItems(RE::Actor* a_actor, const RE::BGSOutfit* a_outfit)
        {
            for (const auto form : a_outfit->outfitItems) {
                if (!form)
                    continue;
                if (const auto leveled = form->As<RE::TESLevItem>()) {
                    RE::BSScrapArray<RE::CALCED_OBJECT> calced;
                    leveled->CalculateCurrentFormList(a_actor->GetLevel(), 1, calced, 0, false);
                    for (const auto& item : calced)
                        AddOutfitItem(a_actor, item.form, item.count, a_outfit);
                } else {
                    AddOutfitItem(a_actor, form, 1, a_outfit);
                }
            }
        }

        // The leader's game: Skyrim's SetOutfit (0x140a02770 in 1.7.104) step for step, except that the items go in
        // through AddOutfitItems and the inventory isn't rebuilt (InitInventoryIfRequired). The rebuild takes every outfit
        // item away (unless the NPC has the SkipOutfitItems keyword) and the engine then puts them back unseen.
        void ChangeHere(RE::Actor* a_actor, RE::BGSOutfit* a_outfit, bool a_sleep, const char* a_why)
        {
            const auto npc = a_actor->GetActorBase();
            const auto old = Current(npc, a_sleep);
            if (old == a_outfit)
                return;
            a_actor->RemoveOutfitItems(old);  // like Skyrim's: an NPC without an outfit loses every outfit item
            SetRecord(npc, a_outfit, a_sleep);
            AddOutfitItems(a_actor, a_outfit);
            if (!a_actor->IsDisabled())
                a_actor->AddWornOutfit(a_outfit, true);
            g_changedAt[a_actor->GetFormID()] = NowMs();
            SKSE::log::info("outfit of {:X}{}: {:X} -> {:X} ({}), for the party", a_actor->GetFormID(), a_sleep ? " (sleep)" : "",
                old ? old->GetFormID() : 0, a_outfit->GetFormID(), a_why);
            if (Shareable(a_actor) && Shareable(a_outfit))
                Net::Queue(Message(a_actor, a_outfit, a_sleep));  // the others note it
        }

        void SetOutfit(RE::BSScript::IVirtualMachine* a_vm, RE::VMStackID a_stack, RE::Actor* a_self, RE::BGSOutfit* a_outfit, bool a_sleep)
        {
            if (!a_self)
                return;  // the script engine already reported the call on None
            if (!a_outfit) {
                a_vm->TraceStack("Cannot set a None outfit", a_stack);
                return;
            }
            const auto npc = a_self->GetActorBase();
            if (!npc || a_self->IsPlayerRef() || !Net::IsConnected() || !Net::HasPeers()) {
                if (a_sleep)  // Skyrim's own SetOutfit
                    a_self->SetSleepOutfit(a_outfit, true);
                else
                    a_self->SetDefaultOutfit(a_outfit, true);
                return;
            }
            if (Net::IsReference()) {
                ChangeHere(a_self, a_outfit, a_sleep, "script");
                return;
            }
            // A member's game: the leader's game makes the change, and its items reach this game through Skyrim Together.
            if (!SetRecord(npc, a_outfit, a_sleep))
                return;
            SKSE::log::info("outfit of {:X}{} -> {:X} by a script here: asking the leader's game", a_self->GetFormID(), a_sleep ? " (sleep)" : "",
                a_outfit->GetFormID());
            if (Shareable(a_self) && Shareable(a_outfit))
                Net::Queue(Message(a_self, a_outfit, a_sleep), Net::LeaderId());
        }
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        // Not callable from tasklets: runs on the main thread, as the inventory and Skyrim Together expect.
        a_vm->RegisterFunction("SetOutfit", "Actor", SetOutfit);
        SKSE::log::info("Actor.SetOutfit replaced: outfit changes reach the whole party");
        return true;
    }

    void Apply(std::uint32_t a_sender, const std::string& a_message)
    {
        const auto parts = Split(std::string_view(a_message).substr(2), '|');
        RE::FormID actorId = 0, outfitId = 0;
        int        sleep = 0;
        if (parts.size() != 3 || !ParseNumber(parts[0], actorId, 16) || !ParseNumber(parts[1], outfitId, 16) || !ParseNumber(parts[2], sleep))
            return;
        const auto actor = RE::TESForm::LookupByID<RE::Actor>(actorId);
        const auto outfit = RE::TESForm::LookupByID<RE::BGSOutfit>(outfitId);
        const auto npc = actor ? actor->GetActorBase() : nullptr;
        if (!npc || !outfit || actor->IsPlayerRef())
            return;

        if (Net::IsReference()) {
            if (const auto it = g_changedAt.find(actorId); it != g_changedAt.end() && NowMs() - it->second < kOwnChangeHoldMs) {
                SKSE::log::info("{} asked for outfit {:X} on {:X}, but this game just changed it: keeping it", a_sender, outfitId, actorId);
                return;
            }
            ChangeHere(actor, outfit, sleep != 0, "a party member's script");
        } else if (a_sender == Net::LeaderId() && SetRecord(npc, outfit, sleep != 0)) {
            SKSE::log::info("outfit of {:X}{} -> {:X} on the leader's game: noted", actorId, sleep ? " (sleep)" : "", outfitId);
        }
    }

    void OnGameUnloaded()
    {
        g_changedAt.clear();
    }
}
