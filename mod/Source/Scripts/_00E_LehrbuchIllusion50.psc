Scriptname _00E_LehrbuchIllusion50 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Illusion", 50, _00E_LehrbuchIllusionTo50, _00E_Levelsystem_sSkillNameIllusion)
EndEvent

Potion Property _00E_LehrbuchIllusionTo50 Auto
Message Property _00E_Levelsystem_sSkillNameIllusion Auto
