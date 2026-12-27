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
	; only the game that took her axes has them here
	If kLeftAxe
		Self.AddItem(kLeftAxe, 1, True)
		kLeftAxe = None
	EndIf
	If kRightAxe
		Self.AddItem(kRightAxe, 1, True)
		kRightAxe = None
	EndIf
EndEvent

Event OnEnterBleedout()

	; a member's copy: the leader's game transforms her (see the notes at the top), only her scene waits for this
	If !EnderalAllTogether.RunsHere()
		If !bTransformed
			bTransformed = True
			Self.SetGhost(True) ; as below
			Utility.Wait(7)
			Self.SetGhost(False)
		EndIf
		Return
	EndIf

	if !bTransformed

		bTransformed = True
		If EnderalAllTogether.IsLoaded() && EnderalAllTogether.InCoop()
			Self.SetGhost(True) ; EAT: a party kept hitting her while she kneels
		EndIf
		Utility.Wait(2)
		If EnderalAllTogether.IsLoaded()
			EnderalAllTogether.ShareSceneStep("RagaKneels") ; EAT: the members show EATTransformEffects
		EndIf
		Self.SetGhost(True)
		Self.RestoreActorValue("Health", Self.GetBaseActorValue("Health"))
		Self.KnockAreaEffect(1, 1024)
		ObjectReference kExplosion = Self.PlaceAtMe(PowerRacialWoodElfCommandAnimalExplosion01)
		If EnderalAllTogether.IsLoaded()
			EnderalAllTogether.LogNpc(Self, "gets up, explosion placed " + (kExplosion != None))
		EndIf
		Self.StopCombat()
		Self.StopCombatAlarm()
		Self.EvaluatePackage()
		Self.PlayIdle(IdleDrinkPotion)
		Utility.Wait(5)
		Self.SetGhost(False)
		; EAT: the werewolf spell equips her axes again and her copies keep holding them, so she loses them until she dies
		kLeftAxe = Self.GetEquippedWeapon(True)
		kRightAxe = Self.GetEquippedWeapon()
		If kLeftAxe
			Self.UnequipItemEx(kLeftAxe, 2, True) ; both can be the same axe
			Self.RemoveItem(kLeftAxe, 1, True)
		EndIf
		If kRightAxe
			Self.UnequipItemEx(kRightAxe, 1, True)
			Self.RemoveItem(kRightAxe, 1, True)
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

; EAT: the transformation as a member sees it, from the moment the leader's game has her kneel. The werewolf spell only
; lends its shader: cast here, it would change her race itself.
Function EATTransformEffects()

	Self.KnockAreaEffect(1, 1024) ; the leader's game can't knock this player down
	ObjectReference kExplosion = Self.PlaceAtMe(PowerRacialWoodElfCommandAnimalExplosion01)
	EnderalAllTogether.LogNpc(Self, "kneels, explosion placed " + (kExplosion != None) + ", 3D loaded " + Self.Is3DLoaded())
	Utility.Wait(7.25) ; 5 until the spell, 2.25 until its shader
	EffectShader kShader = Game.GetFormFromFile(0x000EBECD, "Skyrim.esm") as EffectShader
	If kShader && !Self.IsDead()
		kShader.Play(Self, 4.0)
	EndIf

EndFunction

;=====================================================================================
;              							PROPERTIES                  					 
;=====================================================================================

float fHealthMultiplicator = 2.0
int iUnarmedDamage = 40
int iDamageResist = 70
Weapon kLeftAxe
Weapon kRightAxe

bool Property bTransformed Auto Hidden Conditional
bool Property bTransformedFinished Auto Hidden Conditional

Explosion Property PowerRacialWoodElfCommandAnimalExplosion01 Auto

Race Property WerewolfRace Auto
Race Property WerewolfBeastRace Auto

Spell Property AbWerewolf Auto
Spell Property WerewolfChange Auto

Idle Property IdleDrinkPotion Auto