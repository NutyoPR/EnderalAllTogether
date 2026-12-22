Scriptname _00E_HandwerksbuchAlchemy25 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Alchemy", 25, _00E_HandwerksbuchAlchemyTo25, _00E_Levelsystem_sSkillNameAlchemy)
EndEvent

Potion Property _00E_HandwerksbuchAlchemyTo25 Auto
Message Property _00E_Levelsystem_sSkillNameAlchemy Auto
