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

    // This game asked the leader for the party's state: its own changes wait until that state is in (the stream of "N"
    // chunks goes quiet) or for a few seconds at most. A script changing a value as the save loads would otherwise send
    // this save's old value to the leader before the leader's state replaced it here.
    void AwaitState();
    // True while that wait lasts (objectives wait with the globals).
    bool AwaitingState();

    // Sends any value that changed on this machine since the last check.
    void Poll();

    // Applies a message from another player: a change ("A", "S", "M") or part of the leader's state ("N").
    void Apply(std::uint32_t a_sender, const std::string& a_message);

    // Sends this game's full state (in chunks) to one player who just joined.
    void QueueSnapshot(std::uint32_t a_to);
}
