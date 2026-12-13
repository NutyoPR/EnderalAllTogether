#pragma once

#include <string>

// Keeping the party together in Enderal's single-player scenes: one machine places NPCs (IsDesignatedPlayer), a scene
// letting go of the player on one game releases the partner too (ShareRelease), Myrad travel brings the party along
// (ShareTravel), and an unstuck key undoes whatever a scene left behind. Scripts use these through EnderalAllTogether.psc.
namespace EAT::Party
{
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // The unstuck key (Keys): undoes what a broken scene left on this game (fade, controls, music, guards that won't stop
    // fighting over a bounty, a partner stuck in an animation). Main thread.
    void Unstuck();

    // Main thread: "X|release", "T|<marker>|<cell>|<worldspace>|<x>|<y>|<z>|<angle>" (or just "T|<marker>"), "Y|<actor form ID>|<change>", "W|mount" or
    // "E|1|<ms>" / "E|0" (Eye of the Storm started / ended) or "B|<victim>|<target>|<damage mult>|<seconds>" (Eldritch
    // Blood) from another player.
    void Apply(std::uint32_t a_sender, const std::string& a_message);

    // Main menu, or a save about to load: forget partners' slowdowns, pending resets, travel and frenzies.
    void OnGameUnloaded();

    // Main thread: a party member left (or disconnected): their Eye of the Storm no longer slows this game.
    void OnPeerLeft(std::uint32_t a_player);

    // Main thread, up to 60 times per second: partners' frenzies waiting for their victim to load here, pending
    // animation resets of other players, slowdowns whose end never came.
    void Tick();
}
