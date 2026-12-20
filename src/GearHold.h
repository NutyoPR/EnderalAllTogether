#pragma once

// MQ05's ritual (_00E_MQ05_Functions.PlayerDrinksPotion, stage 90) and MQ06's vision (_00E_MQ06_Functions.SetUp) take
// the player's whole inventory; vanilla keeps it in MQ05ContainerREF, a chest in SuntempleKuratorium. Each player's game
// strips its own player, but Skyrim Together syncs that chest: the first player to reach it keeps their copy and the
// others' copies are replaced by it, so their gear was gone. Here each game keeps its own player's gear in a chest no one
// reaches (EnderalAllTogether.esp's _EAT_GearHoldREF, in the holding cell SichereTruhe) and hands it all back once the
// player has spoken to Calia in MQ06 (stage 25 or later: her conversation's branches set 25, 27, 30 or 31) and has
// control again. MQ06's strip goes there directly (EAT's copy of the vision scene script); MQ05's lands in the chest
// while no one is in its cell, and is moved on from there before anyone can be.
namespace EAT::GearHold
{
    // Main thread, up to 60 times per second, also when playing alone.
    void Tick();
}
