#include "Vision.h"

#include <vector>

#include "Papyrus.h"
#include "Work.h"

namespace EAT::Vision
{
    namespace
    {
        // The list's form IDs. Main thread: a script can be adding to the list at the same moment on its own thread.
        std::vector<RE::FormID> IdsOf(RE::FormID a_listId)
        {
            std::vector<RE::FormID> ids;
            const auto              list = a_listId ? RE::TESForm::LookupByID<RE::BGSListForm>(a_listId) : nullptr;
            if (!list)
                return ids;
            for (const auto form : list->forms)
                if (form)
                    ids.push_back(form->GetFormID());
            if (list->scriptAddedTempForms)
                for (const auto id : *list->scriptAddedTempForms)
                    ids.push_back(id);
            return ids;
        }

        // Involved actors: enabled and half transparent (start) or opaque again (end). Frozen actors: AI off / on.
        // Returns the involved actors that exist, for their visual effect (that stays in Papyrus).
        RE::BSScript::LatentStatus Apply(RE::VMStackID a_stack, RE::BGSListForm* a_refs, RE::BGSListForm* a_freeze, bool a_start)
        {
            // Only the lists' IDs here, on the script thread; they are read with the rest on the main thread.
            Work::Push([a_stack, a_start, refsId = a_refs ? a_refs->GetFormID() : 0, freezeId = a_freeze ? a_freeze->GetFormID() : 0] {
                const auto              refs = IdsOf(refsId);
                const auto              freeze = IdsOf(freezeId);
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
        // Fast: they only queue work (the lists are read on the main thread).
        a_vm->RegisterLatentFunction<std::vector<RE::Actor*>>("ApplyVisionStart", Papyrus::kScript, ApplyVisionStart, true);
        a_vm->RegisterLatentFunction<std::vector<RE::Actor*>>("ApplyVisionEnd", Papyrus::kScript, ApplyVisionEnd, true);
        return true;
    }
}
