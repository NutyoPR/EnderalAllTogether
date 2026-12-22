Scriptname _00E_FS_Affinity_NightwolfSC extends activemagiceffect  

Perk Property _00E_Affinity_AbNightwolfPerk_IncreaseSneakDamage Auto
_FS_TheriantrophistControlQuest Property ControlQuest Auto
Spell Property _00E_FS_Affinity_AbNightwolf_InvisibilitySP Auto

bool sneakBoostCooldowned = true

Event OnEffectStart(Actor akTarget, Actor akCaster)
	; Enderal AllTogether: Skyrim Together copies this effect to the player's copy on the other games; only the player
	; it's really on may run it, or it would act on whoever is local there.
	If akTarget != Game.GetForm(0x14) as Actor
		Return
	EndIf
	akTarget.addPerk(_00E_Affinity_AbNightwolfPerk_IncreaseSneakDamage)
	ControlQuest.GetAffinityControl().RegisterForNightwolfAffinityEvents(self)
EndEvent

Event OnEffectFinish(Actor akTarget, Actor akCaster)
	; Enderal AllTogether: Skyrim Together copies this effect to the player's copy on the other games; only the player
	; it's really on may run it, or it would act on whoever is local there.
	If akTarget != Game.GetForm(0x14) as Actor
		Return
	EndIf
	akTarget.RemovePerk(_00E_Affinity_AbNightwolfPerk_IncreaseSneakDamage)
	ControlQuest.GetAffinityControl().UnRegisterForNightwolfAffinityEvents()
EndEvent

Function OnSneakStart()
	if (sneakBoostCooldowned)
		_00E_FS_Affinity_AbNightwolf_InvisibilitySP.Cast(self.getTargetActor())
		sneakBoostCooldowned = false
		RegisterForSingleUpdate(60)
	Endif
EndFunction

Event OnUpdate()
	sneakBoostCooldowned = true
EndEvent