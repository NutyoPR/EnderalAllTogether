#pragma once

#include <cstdint>
#include <string>

// NPC outfit changes in a party. Skyrim's SetOutfit takes the old outfit away and equips the new one through functions
// Skyrim Together watches, but adds the new outfit's items from inside its inventory code, which it doesn't: the other
// games get the removals and the equips without the items, and the NPC stands there naked (Calia after MQ06's chest).
//
// In a party the leader's game, which runs the story NPCs, makes the change itself: the same steps as Skyrim's, but the
// items go in the way AddItem puts them, which Skyrim Together sends, before they are equipped. The other games only
// note the NPC's new outfit (their copy of the NPC follows the leader's) and, when one of their own scripts changed it,
// ask the leader's game to make the change.
namespace EAT::Outfits
{
    // Replaces Actor.SetOutfit.
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // Main thread: "F|<actor>|<outfit>|<sleep 0/1>" from another player. On the leader's game a member's request to
    // change the outfit, on a member's game the leader's change to note.
    void Apply(std::uint32_t a_sender, const std::string& a_message);

    // Main menu, or a save about to load.
    void OnGameUnloaded();
}
