Scriptname _00E_Theriantrophist_ToggleDetectLife extends activemagiceffect  

Spell Property _00E_Theriantrophist_DetectLife Auto
GlobalVariable Property _00E_Theriantrophist_DetectLifeSwitchedOff Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akCaster != Game.GetPlayer() ; EAT: only on the caster's game, not where Skyrim Together replays it
		Return
	EndIf
	if (_00E_Theriantrophist_DetectLifeSwitchedOff.getValueInt() != 0)
		_00E_Theriantrophist_DetectLifeSwitchedOff.setValueInt(0)
		_00E_Theriantrophist_DetectLife.Cast(self.getTargetActor())
	Else
		_00E_Theriantrophist_DetectLifeSwitchedOff.setValueInt(1)
	Endif
EndEvent