Scriptname _00E_LehrbuchMarksman50 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadPrimarySkillBook("Marksman", 50, _00E_LehrbuchMarksmanTo50, _00E_Levelsystem_sSkillNameMarksman)
EndEvent

Potion Property _00E_LehrbuchMarksmanTo50 Auto
Message Property _00E_Levelsystem_sSkillNameMarksman Auto
