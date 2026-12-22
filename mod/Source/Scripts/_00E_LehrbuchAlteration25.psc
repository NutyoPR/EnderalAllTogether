Scriptname _00E_LehrbuchAlteration25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Alteration", 25, _00E_LehrbuchAlterationTo25, _00E_Levelsystem_sSkillNameAlteration)
EndEvent

Potion Property _00E_LehrbuchAlterationTo25 Auto
Message Property _00E_Levelsystem_sSkillNameAlteration Auto
