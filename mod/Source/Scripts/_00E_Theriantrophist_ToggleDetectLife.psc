Scriptname _00E_Theriantrophist_ToggleDetectLife extends activemagiceffect  

Spell Property _00E_Theriantrophist_DetectLife Auto
GlobalVariable Property _00E_Theriantrophist_DetectLifeSwitchedOff Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	; Enderal AllTogether: Skyrim Together replays a party member's werewolf hits and powers on the other games; only the
	; game of the player who did it may run this, or it would act on whoever is local there.
	If akCaster != Game.GetForm(0x14) as Actor
		Return
	EndIf
	if (_00E_Theriantrophist_DetectLifeSwitchedOff.getValueInt() != 0)
		_00E_Theriantrophist_DetectLifeSwitchedOff.setValueInt(0)
		_00E_Theriantrophist_DetectLife.Cast(self.getTargetActor())
	Else
		_00E_Theriantrophist_DetectLifeSwitchedOff.setValueInt(1)
	Endif
EndEvent