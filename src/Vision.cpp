#include "Vision.h"

#include <vector>

#include "Papyrus.h"
#include "Work.h"

namespace EAT::Vision
{
    namespace
    {
        // Form IDs only: the list is read on the script thread, the forms are looked up again on the main thread.
        std::vector<RE::FormID> IdsOf(RE::BGSListForm* a_list)
        {
            std::vector<RE::FormID> ids;
            if (!a_list)
                return ids;
            for (const auto form : a_list->forms)
                if (form)
                    ids.push_back(form->GetFormID());
            if (a_list->scriptAddedTempForms)
                for (const auto id : *a_list->scriptAddedTempForms)
                    ids.push_back(id);
            return ids;
        }

        // Involved actors: enabled and half transparent (start) or opaque again (end). Frozen actors: AI off / on.
        // Returns the involved actors that exist, for their visual effect (that stays in Papyrus).
        RE::BSScript::LatentStatus Apply(RE::VMStackID a_stack, RE::BGSListForm* a_refs, RE::BGSListForm* a_freeze, bool a_start)
        {
            Work::Push([a_stack, a_start, refs = IdsOf(a_refs), freeze = IdsOf(a_freeze)] {
                std::vector<RE::Actor*> actors;
                actors.reserve(refs.size());
                for (const auto id : refs) {
                    const auto actor = RE::TESForm::LookupByID<RE::Actor>(id);
                    if (!actor)
                        continue;
                    if (a_start && actor->IsDisabled())
                        actor->Enable(false);
                    actor->SetAlpha(a_start ? 0.5f : 1.0f);
                    actors.push_back(actor);
                }
                for (const auto id : freeze)
                    if (const auto actor = RE::TESForm::LookupByID<RE::Actor>(id))
                        actor->EnableAI(!a_start);
                if (const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton())
                    vm->ReturnLatentResult(a_stack, actors);
            });
            return RE::BSScript::LatentStatus::kStarted;
        }

        RE::BSScript::LatentStatus ApplyVisionStart(RE::BSScript::Internal::VirtualMachine*, RE::VMStackID a_stack, RE::StaticFunctionTag*,
            RE::BGSListForm* a_refs, RE::BGSListForm* a_freeze)
        {
            return Apply(a_stack, a_refs, a_freeze, true);
        }

        RE::BSScript::LatentStatus ApplyVisionEnd(RE::BSScript::Internal::VirtualMachine*, RE::VMStackID a_stack, RE::StaticFunctionTag*,
            RE::BGSListForm* a_refs, RE::BGSListForm* a_freeze)
        {
            return Apply(a_stack, a_refs, a_freeze, false);
        }
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        // Fast: they only read form data and queue work.
        a_vm->RegisterLatentFunction<std::vector<RE::Actor*>>("ApplyVisionStart", Papyrus::kScript, ApplyVisionStart, true);
        a_vm->RegisterLatentFunction<std::vector<RE::Actor*>>("ApplyVisionEnd", Papyrus::kScript, ApplyVisionEnd, true);
        return true;
    }
}
