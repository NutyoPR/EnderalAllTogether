Scriptname _00E_HandwerksbuchEnchanting75 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Enchanting", 75, _00E_HandwerksbuchEnchantingTo75, _00E_Levelsystem_sSkillNameEnchantment)
EndEvent

Potion Property _00E_HandwerksbuchEnchantingTo75 Auto
Message Property _00E_Levelsystem_sSkillNameEnchantment Auto
