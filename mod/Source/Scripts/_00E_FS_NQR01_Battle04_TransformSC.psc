Scriptname _00E_FS_NQR01_Battle04_TransformSC extends Actor Conditional 
; Raga Shadowclaw, the Dust Pit's fourth fight (FS_NQR01): at 0 health she goes into bleedout and turns into a werewolf.

; EAT: Skyrim Together downs her copies when the leader's game has her at 0 health, even in bleedout. So only the leader's
; game transforms her, and her new race and her death there are shared ("npcrace:", "npcdead:").

;=====================================================================================
;              							EVENTS                  					 
;=====================================================================================

Event OnUpdate()

	If Self.GetRace() == WerewolfRace || Self.GetRace() == WerewolfBeastRace
		Self.SetGhost(False)
	Else
		RegisterForSingleUpdate(2)
	EndIf

EndEvent

Event OnLoad()
	; she died on the leader's game while this one didn't have her loaded
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ApplySharedRace(Self, False)
		EnderalAllTogether.ApplySharedDeath(Self, False)
	EndIf
EndEvent

Event OnRaceSwitchComplete()

	If !EnderalAllTogether.IsLoaded() || (Self.GetRace() != WerewolfRace && Self.GetRace() != WerewolfBeastRace)
		Return
	EndIf
	If !EnderalAllTogether.RunsHere()
		bTransformed = True
		bTransformedFinished = True
	ElseIf EnderalAllTogether.InCoop()
		EnderalAllTogether.ShareValue("npcrace:" + Self.GetFormID(), Self.GetRace().GetFormID())
	EndIf
	EnderalAllTogether.ApplySharedDeath(Self, False)

EndEvent

Event OnDeath(Actor akKiller)
	If EnderalAllTogether.RunsHere()
		EnderalAllTogether.ShareDeath(Self)
	EndIf
EndEvent

Event OnEnterBleedout()

	; a member's copy: the leader's game transforms her (see the notes at the top), only her scene waits for this
	If !EnderalAllTogether.RunsHere()
		bTransformed = True
		Return
	EndIf

	if !bTransformed

		bTransformed = True
		Utility.Wait(2)
		Self.SetGhost(True)
		Self.RestoreActorValue("Health", Self.GetBaseActorValue("Health"))
		Self.KnockAreaEffect(1, 1024)
		Self.PlaceAtMe(PowerRacialWoodElfCommandAnimalExplosion01) 
		Self.StopCombat()
		Self.StopCombatAlarm()
		Self.EvaluatePackage()
		Self.PlayIdle(IdleDrinkPotion)
		Utility.Wait(5)
		Self.SetGhost(False)
		; EAT: the race change drops them here only, her copies kept holding the axes
		Weapon kLeft = Self.GetEquippedWeapon(True)
		Weapon kRight = Self.GetEquippedWeapon()
		If kLeft
			Self.UnequipItemEx(kLeft, 2, True) ; both can be the same axe
		EndIf
		If kRight
			Self.UnequipItemEx(kRight, 1, True)
		EndIf
		AbWerewolf.Cast(Self, Self)
		WerewolfChange.Cast(Self, Self)
		Self.SetActorValue("Health", Self.GetBaseActorValue("Health")*fHealthMultiplicator)
		Self.SetActorValue("UnarmedDamage", iUnarmedDamage)
		Self.SetActorValue("DamageResist", iDamageResist)
		Self.GetActorBase().SetEssential(False)
		RegisterForSingleUpdate(5)
		bTransformedFinished = True
		Self.SetActorValue("Aggression", 3)
		Self.StartCombat(Game.GetPlayer())
		
	EndIf

EndEvent

;=====================================================================================
;              							PROPERTIES                  					 
;=====================================================================================

float fHealthMultiplicator = 2.0
int iUnarmedDamage = 40
int iDamageResist = 70

bool Property bTransformed Auto Hidden Conditional
bool Property bTransformedFinished Auto Hidden Conditional

Explosion Property PowerRacialWoodElfCommandAnimalExplosion01 Auto

Race Property WerewolfRace Auto
Race Property WerewolfBeastRace Auto

Spell Property AbWerewolf Auto
Spell Property WerewolfChange Auto

Idle Property IdleDrinkPotion Auto