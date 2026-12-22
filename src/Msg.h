#pragma once

#include <array>
#include <string_view>

// Every message between the party's games starts with one of these. The check below fails the build when one of them
// starts another, so no two modules can read each other's messages (scene steps once used GlobalSync's "S|").
namespace EAT::Msg
{
    inline constexpr std::string_view kAskState = "R";       // whole message: send me the party's state
    inline constexpr std::string_view kRelease = "X|";       // Party: a scene let go of the player
    inline constexpr std::string_view kTravel = "T|";        // Party: follow to a destination
    inline constexpr std::string_view kMountReset = "W|";    // Party: the Myrad flight ended
    inline constexpr std::string_view kSlowTime = "E|";      // Party: Eye of the Storm started / ended
    inline constexpr std::string_view kFrenzy = "B|";        // Party: Eldritch Blood
    inline constexpr std::string_view kSceneStep = "P|";     // Party: a cutscene step from the leader
    inline constexpr std::string_view kVoice = "V|";         // Voice: a line to hear
    inline constexpr std::string_view kLineScript = "L|";    // LineScripts: a conversation line's script
    inline constexpr std::string_view kObjective = "O|";     // ObjectiveSync: one change
    inline constexpr std::string_view kObjectives = "ON|";   // ObjectiveSync: the leader's state
    inline constexpr std::string_view kValue = "K|";         // SharedValues: one value
    inline constexpr std::string_view kCount = "KC|";        // SharedValues: a counter's difference
    inline constexpr std::string_view kValues = "KN|";       // SharedValues: the leader's state
    inline constexpr std::string_view kAddGlobal = "A|";     // GlobalSync: a difference
    inline constexpr std::string_view kSetGlobal = "S|";     // GlobalSync: a value
    inline constexpr std::string_view kMaxGlobal = "M|";     // GlobalSync: a value that only rises
    inline constexpr std::string_view kGlobals = "N|";       // GlobalSync: the leader's state

    inline constexpr std::array kAll = { kAskState, kRelease, kTravel, kMountReset, kSlowTime, kFrenzy, kSceneStep, kVoice,
        kLineScript, kObjective, kObjectives, kValue, kCount, kValues, kAddGlobal, kSetGlobal, kMaxGlobal, kGlobals };

    consteval bool Distinct()
    {
        for (std::size_t i = 0; i < kAll.size(); ++i)
            for (std::size_t j = 0; j < kAll.size(); ++j)
                if (i != j && kAll[i].starts_with(kAll[j]))
                    return false;
        return true;
    }
    static_assert(Distinct(), "a message prefix starts another one");

    // The message's text after a_prefix (empty if it's shorter).
    constexpr std::string_view Body(std::string_view a_message, std::string_view a_prefix)
    {
        return a_message.size() > a_prefix.size() ? a_message.substr(a_prefix.size()) : std::string_view{};
    }
}
