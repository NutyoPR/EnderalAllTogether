Scriptname _00E_LehrbuchTwohanded25 extends activemagiceffect      
      
Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("TwoHanded", 25, _00E_LehrbuchTwohandedTo25, _00E_Levelsystem_sSkillNameTwoHanded)
EndEvent

Potion Property _00E_LehrbuchTwohandedTo25 Auto
Message Property _00E_Levelsystem_sSkillNameTwoHanded Auto
