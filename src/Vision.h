#pragma once

// Enderal's visions without time stop (_00E_VisionControl) change every involved and frozen actor. Done from Papyrus,
// each call waits a frame (actors popped in one by one); these latent natives queue all of it for the main thread
// (Work), where it happens in one frame, and resume the script afterwards.
namespace EAT::Vision
{
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);
}
