Scriptname _00E_LehrbuchOnehanded25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("OneHanded", 25, _00E_LehrbuchOnehandedTo25, _00E_Levelsystem_sSkillNameOneHanded)
EndEvent

Potion Property _00E_LehrbuchOnehandedTo25 Auto
Message Property _00E_Levelsystem_sSkillNameOneHanded Auto
