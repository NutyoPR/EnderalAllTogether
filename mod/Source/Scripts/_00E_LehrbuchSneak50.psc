Scriptname _00E_LehrbuchSneak50 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Sneak", 50, _00E_LehrbuchSneakTo50, _00E_Levelsystem_sSkillNameSneaking)
EndEvent

Potion Property _00E_LehrbuchSneakTo50 Auto
Message Property _00E_Levelsystem_sSkillNameSneaking Auto
