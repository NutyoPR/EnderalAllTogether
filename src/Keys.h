#pragma once

// The plugin's keys, from EnderalAllTogether.ini: the unstuck key (Party::Unstuck) and, in debug builds, the EATBench key
// (tools/BENCH.md). Only while the game itself has the input: never in a menu, the console or chat.
namespace EAT::Keys
{
    // Reads the keys and starts listening (data loaded).
    void Install();
}
