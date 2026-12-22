#pragma once

#include <string>

// With Skyrim Together's party dialogue the leader's game runs the conversation and the others watch it in a copy of the
// dialogue menu, so a line's scripts (the High One vision's see-through characters, for one) would run on the leader's
// game only.
//
// The leader's game sends each line of its conversation as "L|b|<speaker>|<info>" when it starts and "L|e|<speaker>|
// <info>" when it ends; a game whose player takes part (the party dialogue menu is up, or was a moment ago) runs that
// line's begin or end script here, the way the engine does: the same event, handed to the script engine only (SkyrimVM's
// TESTopicInfoEvent handler, 1409df7d0 on 1.7.104, picks the line's fragment and runs it with the speaker as
// akSpeakerRef). Quest stages a script sets are already shared, so setting them again here changes nothing.
namespace EAT::LineScripts
{
    // Starts listening for this game's dialogue lines (data loaded).
    void Install();

    // Main thread: a line of the leader's conversation.
    void Apply(std::uint32_t, std::string_view a_message);

    // Main thread, up to 60 times per second: notices when the party dialogue menu was last up.
    void Tick();

    // Main menu, or a save about to load.
    void OnGameUnloaded();
}
