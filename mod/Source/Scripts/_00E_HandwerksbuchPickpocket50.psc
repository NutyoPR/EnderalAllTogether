Scriptname _00E_HandwerksbuchPickpocket50 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Pickpocket", 50, _00E_HandwerksbuchPickpocketTo50, _00E_Levelsystem_sSkillNamePickpocket)
EndEvent

Potion Property _00E_HandwerksbuchPickpocketTo50 Auto
Message Property _00E_Levelsystem_sSkillNamePickpocket Auto
