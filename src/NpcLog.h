#pragma once

// Writes what happens to the NPCs around the player to the plugin's log, on every game: going down, dying and getting up,
// being knocked over, race and weapon changes, essential and protected coming and going, and a body that lies on the
// ground while its NPC is alive. Comparing two games' lines shows where a copy stopped following its owner. Only changes.
namespace EAT::NpcLog
{
    // EnderalAllTogether.LogLine and LogNpc: a script's own lines in this log.
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // Main thread, every frame in the world.
    void Tick();

    // Main menu, or a save about to load.
    void OnGameUnloaded();
}
