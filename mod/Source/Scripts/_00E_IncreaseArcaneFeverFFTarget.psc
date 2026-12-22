Scriptname _00E_IncreaseArcaneFeverFFTarget extends activemagiceffect  

event OnInit()
	fMagnitude = PlayerREF.GetActorValue("LastFlattered")
endevent

Event OnEffectFinish(Actor akTarget, Actor akCaster)

	If akCaster != PlayerREF ; EAT: only on the caster's game, not where Skyrim Together replays it
		Return
	EndIf
	
	fMagnitude -= PlayerREF.GetActorValue("LastFlattered")
	
	If PlayerREF.HasPerk(_00E_Class_Thaumaturge_P07_MentalExpert)
		fMagnitude = fMagnitude * 0.67
	EndIf

	PlayerREF.ModActorValue("LastFlattered", -fMagnitude)
	; EAT: arcane fever stops at 100 (Overwhelming Arcane Fever, _00E_EPUpdateFunctions).
	float fOver = -PlayerREF.GetActorValue("LastFlattered") - 100.0
	If fOver > 0.0
		PlayerREF.ModActorValue("LastFlattered", fOver)
		fMagnitude -= fOver
		If fMagnitude < 0.0
			fMagnitude = 0.0
		EndIf
	EndIf
	
	_00E_Player_sArcaneFeverIncreased.Show(fMagnitude, - PlayerREF.GetActorValue("LastFlattered"))
	
	_00E_FS_IncreaseArcaneFeverM.Play(PlayerREF)
	
EndEvent

float fMagnitude

Actor Property PlayerREF Auto
Sound Property _00E_FS_IncreaseArcaneFeverM Auto
Message Property _00E_Player_sArcaneFeverIncreased Auto
Perk Property _00E_Class_Thaumaturge_P07_MentalExpert Auto
