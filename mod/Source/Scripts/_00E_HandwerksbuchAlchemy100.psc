Scriptname _00E_HandwerksbuchAlchemy100 extends activemagiceffect   

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_PlayerFunctions.GetSkillControl().ReadCraftingSkillBook("Alchemy", 100, _00E_HandwerksbuchAlchemyTo99, _00E_Levelsystem_sSkillNameAlchemy)
EndEvent

Potion Property _00E_HandwerksbuchAlchemyTo99 Auto
Message Property _00E_Levelsystem_sSkillNameAlchemy Auto
