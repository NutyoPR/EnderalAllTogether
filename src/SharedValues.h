#pragma once

#include <cstdint>
#include <string>

// Small named values that patched Enderal scripts share with the party, for world state Skyrim Together doesn't
// sync (e.g. which furniture a house has). Scripts call the Papyrus functions in EnderalAllTogether.psc; values
// arriving from the party are stored, kept in the save, and announced with the mod event
// "EnderalAllTogether_Shared" (strArg = key, numArg = value).
namespace EAT::SharedValues
{
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);
    // a_onRevert: a save is about to load or a new game starts (the game's unload).
    void RegisterSerialization(void (*a_onRevert)());

    // Main thread: applies "K|key|value" (a change) or "KN|key=value;..." (the leader's state, taken as is) from another
    // player. Party counters ("count:..." keys, AddSharedCount) travel as differences, "KC|key|difference"; a whole value
    // only ever raises them. ClaimCountDelta keeps how much of a counter this save applied (a value of its own, never
    // shared).
    void Apply(std::uint32_t a_sender, const std::string& a_message);

    // Sends all stored values (chunked) to one player who just joined.
    void QueueSnapshot(std::uint32_t a_to);

    // Main thread, in the world: the heartbeat of this player's tavern game ("tg:beat" while "tg:host" is set), from here
    // because the game runs in message boxes, during which scripts don't run.
    void Tick();
    // Main menu, or a save about to load: no tavern game runs any more.
    void OnGameUnloaded();
}
