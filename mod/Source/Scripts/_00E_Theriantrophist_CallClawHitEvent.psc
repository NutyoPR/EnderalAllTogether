Scriptname _00E_Theriantrophist_CallClawHitEvent extends activemagiceffect

_FS_TheriantrophistControlQuest Property controlQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	; Enderal AllTogether: Skyrim Together replays a party member's werewolf hits and powers on the other games; only the
	; game of the player who did it may run this, or it would act on whoever is local there.
	If akCaster != Game.GetForm(0x14) as Actor
		Return
	EndIf
	controlQuest.GetPlayerAsWerewolfAlias().UpdateChymikumOnCombatHit(akTarget)
	controlQuest.GetAffinityControl().OnWolfCombatHit(akTarget)
EndEvent

