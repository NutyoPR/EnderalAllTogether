#pragma once

#include <string>

// Lines Skyrim Together doesn't get to the other players: those of talking activators (Rys' painting in A Touching
// Effigy, talking statues), which it doesn't relay at all, and the leader's NPCs' scene lines, which it drops when this
// game runs the same scene, even when this game's copy never speaks them (Tealor all through MQ05). Lines go to the party
// as "V|<speaker form ID>|<topic info form ID>"; activators' play right away, scene lines only when this game hasn't
// spoken them itself shortly after and the NPC isn't talking. Only the voice and the text: the line's scripts belong to
// the conversation on the speaker's game and never run here.
namespace EAT::Voice
{
    // Starts listening for lines spoken on this game (data loaded).
    void Install();

    // Main thread: a line another player's game spoke.
    void Apply(std::uint32_t, std::string_view a_message);

    // Main menu, or a save about to load: stops the line playing and forgets the queue.
    void OnGameUnloaded();

    // Main thread, up to 60 times per second: plays queued lines one after another.
    void Tick();
}
