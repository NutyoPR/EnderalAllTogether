Scriptname _00E_Theriantrophist_CallClawHitEvent extends activemagiceffect

_FS_TheriantrophistControlQuest Property controlQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akCaster != Game.GetPlayer() ; EAT: only on the caster's game, not where Skyrim Together replays it
		Return
	EndIf
	controlQuest.GetPlayerAsWerewolfAlias().UpdateChymikumOnCombatHit(akTarget)
	controlQuest.GetAffinityControl().OnWolfCombatHit(akTarget)
EndEvent

