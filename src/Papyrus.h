#pragma once

// Calling Papyrus from the plugin. The call is queued in the script engine and runs on a script thread; nothing waits
// for it. Main thread (or any thread the VM allows dispatching from).
namespace EAT::Papyrus
{
    inline constexpr const char* kScript = "EnderalAllTogether";

    // A global function of a_script. Takes ownership of a_args (RE::MakeFunctionArguments).
    inline void CallGlobal(const char* a_script, const char* a_function, RE::BSScript::IFunctionArguments* a_args)
    {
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
