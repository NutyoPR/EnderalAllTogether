Scriptname _00E_FS_NQR01_Battle04_TransformSC extends Actor Conditional 
; Raga Shadowclaw, the Dust Pit's fourth fight (FS_NQR01): at 0 health she goes into bleedout and turns into a werewolf.

; Enderal AllTogether notes (2026-12-21 co-op test)
; - Skyrim Together kills a copy as soon as the game that runs its AI has it at 0 health. There she was only in her
;   bleedout, so on the member's game she went down too, ran her own transform, dropped her essential flag and then
;   died for good to the next hit: the member's fight ended (teleported out, and a murder bounty for that hit) while
;   the leader's went on against her werewolf form.
; - Only the leader's game (the one that runs her) transforms her now. Its race change makes Skyrim Together respawn
;   the others' copy as a werewolf, and her copy there stays essential, so nothing but the party ends the fight.
; - Her death there is shared ("npcdead:", ApplySharedDeath): Skyrim Together's own death can't kill an essential copy.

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

; The leader's game, or no party (and always without the plugin).
Bool Function RunsHere()
	Return !EnderalAllTogether.IsLoaded() || EnderalAllTogether.IsDesignatedPlayer()
EndFunction

Event OnLoad()
	; she died on the leader's game while this one didn't have her loaded
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ApplySharedDeath(Self, False)
	EndIf
EndEvent

Event OnDeath(Actor akKiller)
	If EnderalAllTogether.IsLoaded() && EnderalAllTogether.InCoop() && EnderalAllTogether.IsDesignatedPlayer()
		EnderalAllTogether.ShareValue("npcdead:" + Self.GetFormID(), 1)
	EndIf
EndEvent

Event OnEnterBleedout()

	; a member's copy: the leader's game transforms her (see the notes at the top)
	If !RunsHere()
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