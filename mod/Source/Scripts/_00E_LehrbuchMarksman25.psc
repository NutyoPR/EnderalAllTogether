Scriptname _00E_LehrbuchMarksman25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Marksman", 25, _00E_LehrbuchMarksmanTo25, _00E_Levelsystem_sSkillNameMarksman)
EndEvent

Potion Property _00E_LehrbuchMarksmanTo25 Auto
Message Property _00E_Levelsystem_sSkillNameMarksman Auto
