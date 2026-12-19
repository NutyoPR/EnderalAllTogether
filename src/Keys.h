#pragma once

// The plugin's keys, from EnderalAllTogether.ini: the unstuck key (Party::Unstuck) and the EATBench key (tools/BENCH.md;
// on in every build while the mod is being tested). Only while the game itself has the input: never in a menu, the console or chat.
namespace EAT::Keys
{
    // Reads the keys and starts listening (data loaded).
    void Install();
}
