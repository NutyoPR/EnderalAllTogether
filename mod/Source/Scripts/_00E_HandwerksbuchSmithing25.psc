Scriptname _00E_HandwerksbuchSmithing25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Smithing", 25, _00E_HandwerksbuchSmithingTo25, _00E_Levelsystem_sSkillNameSmithing)
EndEvent

Potion Property _00E_HandwerksbuchSmithingTo25 Auto
Message Property _00E_Levelsystem_sSkillNameSmithing Auto
