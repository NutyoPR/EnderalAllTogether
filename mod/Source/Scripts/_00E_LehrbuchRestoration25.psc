Scriptname _00E_LehrbuchRestoration25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Restoration", 25, _00E_LehrbuchRestorationTo25, _00E_Levelsystem_sSkillNameRestoration)
EndEvent

Potion Property _00E_LehrbuchRestorationTo25 Auto
Message Property _00E_Levelsystem_sSkillNameRestoration Auto
