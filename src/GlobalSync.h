#pragma once

#include <cstdint>
#include <string>

// Keeps the listed global variables (SyncList.h) the same on every party member's game. All functions run on the
// game's main thread.
namespace EAT::GlobalSync
{
    // Finds the listed globals by editor ID (data loaded).
    void Init();

    // A save was loaded or a new game started: the values in it are the starting point, not changes.
    void OnGameLoaded();
    // Main menu, or a save about to load: nothing to sync until the next OnGameLoaded.
    void OnGameUnloaded();
    bool InGame();

    // Sends any value that changed on this machine since the last check.
    void Poll();

    // Applies a message from another player: a change ("A", "S", "M") or part of the leader's state ("N").
    void Apply(std::uint32_t a_sender, const std::string& a_message);

    // Sends this game's full state (in chunks) to one player who just joined.
    void QueueSnapshot(std::uint32_t a_to);
}
