Scriptname _00E_HandwerksbuchLockpicking100 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Lockpicking", 100, _00E_HandwerksbuchLockpickingTo99, _00E_Levelsystem_sSkillNameLockpick)
EndEvent

Potion Property _00E_HandwerksbuchLockpickingTo99 Auto
Message Property _00E_Levelsystem_sSkillNameLockpick Auto
