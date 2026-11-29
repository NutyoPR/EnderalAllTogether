Scriptname _00E_NQ29_Boss_Werewolf_SC extends Actor
; Arveldhiin the Wanderer (NQ29): at 0 health he enters bleedout and turns into a werewolf for the second phase.

Spell Property AbWerewolf Auto
Spell Property WerewolfChange_Arveldhiin Auto ; Enderal AllTogether: no longer cast, see Transform()
Explosion Property PowerRacialWoodElfCommandAnimalExplosion01 Auto
Explosion Property _00E_FS_Theriantrophist_TransEXP Auto
Explosion Property _00E_MAGEldritchShockExplosionTeleport Auto
ImageSpaceModifier Property _00E_FS_Theriantrophist_TransformIMOD Auto
Quest Property NQ29 Auto
GlobalVariable Property NQ29_MythicalCreaturesMax Auto
GlobalVariable Property NQ29_MythicalCreaturesSlain Auto
Int Property __Config_iObjectiveIndex Auto

Bool bTransformed = False ; the second phase started on this game
Bool bRaceSwapped = False ; he's a werewolf on this game
Bool bHealed = False      ; his second phase health is in place on this game

; Enderal AllTogether notes
; - The second phase used to cast WerewolfChange_Arveldhiin. That spell also carries a werewolf type effect, which makes
;   Skyrim Together sync his animations as a werewolf's the moment it lands, seconds before SetRace actually changes his
;   body: his animation broke on every game. The spell's script did only what Transform() and SwapRace() do, so those
;   run here instead.
; - Skyrim Together doesn't sync an NPC's race, so the game that swaps him shares it ("npcrace:", ApplySharedRace), and
;   a game it reaches first starts the second phase there too (OnRaceSwitchComplete).
; - Skyrim Together only passes on a death from the game that runs his AI, so a death in the werewolf phase is shared
;   ("npcdead:", ApplySharedDeath): no more corpse running around on one game while he fights on the other.
; - Only the game he died on counts him in NQ29_MythicalCreaturesSlain (OnDeath); every game updates the journal.

; What WerewolfChange_Arveldhiin's WerewolfTransformVisualEnderal effect used, read from the plugins because new
; properties aren't filled on the existing reference.
Race Function GetWerewolfRace()
	Return Game.GetFormFromFile(0x00006BB1, "Enderal - Forgotten Stories.esm") as Race ; WerewolfBeastRaceLarge
EndFunction

Armor Function GetTransitionSkin()
	Return Game.GetFormFromFile(0x000F6002, "Skyrim.esm") as Armor ; ArmorFXWerewolfTransitionSkin
EndFunction

Bool Function DiedForParty()
	Return EnderalAllTogether.IsLoaded() && EnderalAllTogether.GetSharedValue("npcdead:" + Self.GetFormID(), 0) == 1
EndFunction

Event OnLoad()
	If !EnderalAllTogether.IsLoaded()
		Return
	EndIf
	; He turned or died on a party member's game while this one didn't have him loaded. A race to swap first: then
	; OnRaceSwitchComplete passes on the death, so he doesn't die before he's a werewolf.
	Bool bWasWerewolf = Self.GetRace() == GetWerewolfRace() ; before the swap: GetRace can report the new race before it's done
	EnderalAllTogether.ApplySharedRace(Self, False)
	If bWasWerewolf
		If DiedForParty()
			EnderalAllTogether.ApplySharedDeath(Self, False)
		ElseIf !bTransformed && !Self.IsDead()
			; turned while this game had him loaded only briefly (or an older save): the second phase starts here too
			bTransformed = True
			bRaceSwapped = True
			StartPhaseTwoFromParty()
		EndIf
	EndIf
EndEvent

Event OnEnterBleedout()
	If bTransformed
		Return
	EndIf
	bTransformed = True
	; His werewolf form came from a party member's game just before he went down here: the second phase started there,
	; so it starts here as well instead of running again.
	If Self.GetRace() == GetWerewolfRace()
		bRaceSwapped = True
		StartPhaseTwoFromParty()
		Return
	EndIf
	Utility.Wait(2)
	Self.KnockAreaEffect(1, 5000)
	Self.PlaceAtMe(PowerRacialWoodElfCommandAnimalExplosion01, 1, False, False)
	AbWerewolf.Cast(Self, Self)
	Transform()
	Self.StopCombat()
	Utility.Wait(2.25)
	(Game.GetFormFromFile(0x000EBECD, "Skyrim.esm") as EffectShader).Play(Self, 0.5) ; WerewolfTrans02FXS, the spell's shader
	Utility.Wait(0.75)
	_00E_FS_Theriantrophist_TransformIMOD.Apply(1.0)
	Self.PlaceAtMe(_00E_FS_Theriantrophist_TransEXP, 1, False, False)
	Self.PlaceAtMe(_00E_MAGEldritchShockExplosionTeleport, 1, False, False)
	Self.RestoreActorValue("Health", Self.GetBaseActorValue("Health"))
	Self.ModActorValue("Health", Self.GetBaseActorValue("Health") / 2)
	bHealed = True
	; Killable only as a werewolf: if the idle never sent its SetRace event, OnRaceSwitchComplete does this once the
	; fallback below swaps him, so he can't die as a human while he's a werewolf on the other games.
	If bRaceSwapped
		Self.GetActorBase().SetEssential(False)
	EndIf
	; the spell's script swapped the race 10 seconds in at the latest
	Utility.Wait(7.0)
	SwapRace()
EndEvent

Function Transform()
	If Self.GetRace() == GetWerewolfRace()
		Return
	EndIf
	Self.EquipItem(GetTransitionSkin(), False, True)
	Self.RegisterForAnimationEvent(Self, "SetRace")
	Self.PlayIdle(Game.GetFormFromFile(0x0002A59D, "Skyrim.esm") as Idle) ; IdleWerewolfTransformation
EndFunction

Event OnAnimationEvent(ObjectReference akSource, String asEventName)
	If asEventName == "SetRace"
		SwapRace()
	EndIf
EndEvent

Function SwapRace()
	If bRaceSwapped
		Return
	EndIf
	bRaceSwapped = True
	EndTransform()
	Race kWerewolf = GetWerewolfRace()
	If !kWerewolf || Self.IsDead() || Self.GetRace() == kWerewolf
		Return
	EndIf
	Self.SetRace(kWerewolf)
	; only the game that swapped him shares it, not the ones it reached
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ShareValue("npcrace:" + Self.GetFormID(), kWerewolf.GetFormID())
	EndIf
EndFunction

; However he became a werewolf: here, or on a party member's game (ApplySharedRace), which can land in the middle of
; the transform idle here, and after which its SetRace event may never come.
Event OnRaceSwitchComplete()
	If Self.GetRace() != GetWerewolfRace()
		Return
	EndIf
	bRaceSwapped = True
	EndTransform()
	If DiedForParty()
		EnderalAllTogether.ApplySharedDeath(Self, False)
	ElseIf !bTransformed
		bTransformed = True
		StartPhaseTwoFromParty()
	ElseIf bHealed
		Self.GetActorBase().SetEssential(False)
	EndIf
EndEvent

; The second phase began on a party member's game before it did here: give him what it gives him (the game that runs his
; AI sends his health anyway), so he isn't left with his first phase health and no longer essential.
Function StartPhaseTwoFromParty()
	If Self.IsDead() || DiedForParty()
		Return
	EndIf
	AbWerewolf.Cast(Self, Self)
	Self.RestoreActorValue("Health", Self.GetBaseActorValue("Health"))
	Self.ModActorValue("Health", Self.GetBaseActorValue("Health") / 2)
	bHealed = True
	Self.GetActorBase().SetEssential(False)
EndFunction

Function EndTransform()
	Self.UnregisterForAnimationEvent(Self, "SetRace")
	Armor kSkin = GetTransitionSkin()
	If kSkin && Self.GetItemCount(kSkin) > 0
		Self.RemoveItem(kSkin, 1, True, None)
	EndIf
EndFunction

Event OnDeath(Actor akKiller)
	Bool bLocalKill = !DiedForParty()
	; Only in the werewolf phase: in the first he only goes into bleedout, and a copy that died early there must not
	; skip the second. Not again when the death came from the party.
	If bLocalKill && EnderalAllTogether.IsLoaded() && Self.GetRace() == GetWerewolfRace()
		EnderalAllTogether.ShareValue("npcdead:" + Self.GetFormID(), 1)
	EndIf
	If !NQ29.IsRunning()
		NQ29.SetCurrentStageID(5)
	EndIf
	NQ29.SetObjectiveDisplayed(__Config_iObjectiveIndex, True, False)
	NQ29.SetObjectiveCompleted(__Config_iObjectiveIndex, True)
	; A death that came from the party was counted where he died, and GlobalSync may have brought that count here
	; already: adding to it again would make it count twice. Kills on two games at once both add to the same value,
	; and GlobalSync keeps the higher one.
	If bLocalKill
		NQ29_MythicalCreaturesSlain.SetValue(NQ29_MythicalCreaturesSlain.GetValue() + 1)
	EndIf
	NQ29.UpdateCurrentInstanceGlobal(NQ29_MythicalCreaturesSlain)
	Int CurrentCount = NQ29_MythicalCreaturesSlain.GetValueInt()
	If CurrentCount >= NQ29_MythicalCreaturesMax.GetValueInt()
		NQ29.SetObjectiveCompleted(0, True)
		NQ29.SetCurrentStageID(10)
	ElseIf NQ29.GetStage() < 10 ; the last creature fell on a party member's game, before its count arrived here
		NQ29.SetObjectiveCompleted(0, False)
		NQ29.SetObjectiveDisplayed(0, True, True)
	EndIf
EndEvent
