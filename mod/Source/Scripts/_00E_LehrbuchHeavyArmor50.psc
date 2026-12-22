Scriptname _00E_LehrbuchHeavyArmor50 extends activemagiceffect      

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("HeavyArmor", 50, _00E_LehrbuchHeavyArmorTo50, _00E_Levelsystem_sSkillNameHeavyArmor)
EndEvent

Potion Property _00E_LehrbuchHeavyArmorTo50 Auto
Message Property _00E_Levelsystem_sSkillNameHeavyArmor Auto
