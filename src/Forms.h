#pragma once

// Facts about game forms that several modules need.
namespace EAT
{
    // Made at runtime (form IDs 0xFF......): such an ID means a different form, or none, on another player's game.
    inline bool IsTemporary(RE::FormID a_id)
    {
        return (a_id >> 24) == 0xFF;
    }

    // Another player's character as this game shows it: Skyrim Together spawns it with a temporary reference and a
    // temporary base built from their appearance. A spawned leveled NPC can have both too, so only use it in a party.
    inline bool IsOtherPlayer(RE::Actor* a_actor)
    {
        if (!a_actor || a_actor->IsPlayerRef() || !IsTemporary(a_actor->GetFormID()))
            return false;
        const auto base = a_actor->GetActorBase();
        return base && IsTemporary(base->GetFormID());
    }

    // A line of a scene's dialogue (its topic is a scene topic). False when it has no topic.
    inline bool IsSceneLine(const RE::TESTopicInfo* a_info)
    {
        const auto topic = a_info ? a_info->parentTopic : nullptr;
        return topic && topic->data.subtype.get() == RE::DIALOGUE_DATA::Subtype::kScene;
    }

    // What an NPC shouts in a fight: attacks, hits, taunts, its death. False when it has no topic.
    inline bool IsCombatLine(const RE::TESTopicInfo* a_info)
    {
        const auto topic = a_info ? a_info->parentTopic : nullptr;
        return topic && topic->data.type.get() == RE::DIALOGUE_TYPE::kCombat;
    }
}
