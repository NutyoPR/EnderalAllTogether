Scriptname _00E_Theriantrophist_DetectLifeSC extends activemagiceffect  

Spell Property _00E_Theriantrophist_DetectLife Auto
GlobalVariable Property _00E_Theriantrophist_DetectLifeSwitchedOff Auto
Shout Property _00E_A0_Theriantrophist_ToggleDetectLife Auto
WordOfPower Property _00E_FS_Theriantrophist_ToggleDetectLife_Word01 Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	; Enderal AllTogether: Skyrim Together copies this effect to the player's copy on the other games; only the player
	; it's really on may run it, or it would act on whoever is local there.
	If akTarget != Game.GetForm(0x14) as Actor
		Return
	EndIf
	RegisterForSingleUpdate(0)
	_TeachToggleBeastInstinctTalent()
EndEvent

Function _TeachToggleBeastInstinctTalent()
	Actor player = Game.getPlayer()
	if !player.HasSpell(_00E_A0_Theriantrophist_ToggleDetectLife)
		Game.getPlayer().addShout(_00E_A0_Theriantrophist_ToggleDetectLife)
		Game.unlockWord(_00E_FS_Theriantrophist_ToggleDetectLife_Word01)
	EndIf
Endfunction

Event OnUpdate()
	if (_00E_Theriantrophist_DetectLifeSwitchedOff.getValueInt() == 0)
		_00E_Theriantrophist_DetectLife.cast(self.getTargetActor())
	Endif
	RegisterForSingleUpdate(5)
Endevent