Scriptname _00E_LehrbuchRestoration100 extends activemagiceffect      
      
Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Restoration", 100, _00E_LehrbuchRestorationTo100, _00E_Levelsystem_sSkillNameRestoration)
EndEvent

Potion Property _00E_LehrbuchRestorationTo100 Auto
Message Property _00E_Levelsystem_sSkillNameRestoration Auto
