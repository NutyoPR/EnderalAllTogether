Scriptname _00E_LehrbuchDestruction25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Destruction", 25, _00E_LehrbuchDestructionTo25, _00E_Levelsystem_sSkillNameDestruction)
EndEvent

Potion Property _00E_LehrbuchDestructionTo25 Auto
Message Property _00E_Levelsystem_sSkillNameDestruction Auto
