Scriptname _00E_LehrbuchSneak100 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Sneak", 100, _00E_LehrbuchSneakTo100, _00E_Levelsystem_sSkillNameSneaking)
EndEvent

Potion Property _00E_LehrbuchSneakTo100 Auto
Message Property _00E_Levelsystem_sSkillNameSneaking Auto
