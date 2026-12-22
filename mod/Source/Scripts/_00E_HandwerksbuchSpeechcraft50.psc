Scriptname _00E_HandwerksbuchSpeechcraft50 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Speechcraft", 50, _00E_HandwerksbuchSpeechcraftTo50, _00E_Levelsystem_sSkillNameSpeechcraft)
EndEvent

Potion Property _00E_HandwerksbuchSpeechcraftTo50 Auto
Message Property _00E_Levelsystem_sSkillNameSpeechcraft Auto
