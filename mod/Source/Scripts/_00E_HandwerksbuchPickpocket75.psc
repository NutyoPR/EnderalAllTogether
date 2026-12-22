Scriptname _00E_HandwerksbuchPickpocket75 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Pickpocket", 75, _00E_HandwerksbuchPickpocketTo75, _00E_Levelsystem_sSkillNamePickpocket)
EndEvent

Potion Property _00E_HandwerksbuchPickpocketTo75 Auto
Message Property _00E_Levelsystem_sSkillNamePickpocket Auto
