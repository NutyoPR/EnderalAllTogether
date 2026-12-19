#pragma once

// Writes the story's timeline to the plugin's log, for finding where a cutscene comes apart in co-op: every scene's
// start and end, its phases, and quest stages as they're set, each with this game's role (leader or not) and whether the
// player takes part in the scene. Only changes, nothing per frame.
//
// When a scene ends, and again a few seconds after the last scene with the player ended, it also writes what is still
// taken from the player: controls (movement, activation, looking, menus), alpha, ghost. A cutscene that leaves those
// behind on one game and not the other is the one to fix (the MQ06 High One vision left activation off on both).
// Screen effects (image space modifiers) aren't listed: the game keeps no list of the active ones a plugin can read.
namespace EAT::SceneLog
{
    // Starts listening for scene and stage events (data loaded).
    void Install();

    // Main thread, up to 60 times per second: the delayed check after the last scene with the player ended.
    void Tick();

    // Main menu, or a save about to load: forgets the pending check.
    void OnGameUnloaded();
}
