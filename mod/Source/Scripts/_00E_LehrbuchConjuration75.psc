Scriptname _00E_LehrbuchConjuration75 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Conjuration", 75, _00E_LehrbuchConjurationTo75, _00E_Levelsystem_sSkillNameConjuration)
EndEvent

Potion Property _00E_LehrbuchConjurationTo75 Auto
Message Property _00E_Levelsystem_sSkillNameConjuration Auto
