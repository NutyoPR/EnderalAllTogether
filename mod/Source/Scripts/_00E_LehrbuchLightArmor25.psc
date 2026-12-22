Scriptname _00E_LehrbuchLightArmor25 extends activemagiceffect

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("LightArmor", 25, _00E_LehrbuchLightArmorTo25, _00E_Levelsystem_sSkillNameLightArmor)
EndEvent

Potion Property _00E_LehrbuchLightArmorTo25 Auto
Message Property _00E_Levelsystem_sSkillNameLightArmor Auto
