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

Bool bTransformed = False
Bool bRaceSwapped = False

; Enderal AllTogether: what WerewolfChange_Arveldhiin's WerewolfTransformVisualEnderal effect used, read from the plugin
; because new properties aren't filled on the existing reference.
Race Function GetWerewolfRace()
	Return Game.GetFormFromFile(0x00006BB1, "Enderal - Forgotten Stories.esm") as Race ; WerewolfBeastRaceLarge
EndFunction

Event OnLoad()
	; Enderal AllTogether: he turned on a party member's game while this one didn't have him loaded.
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ApplySharedRace(Self)
		EnderalAllTogether.ApplySharedDeath(Self)
	EndIf
	; a werewolf already (saved that way, or swapped above): the second phase is under way, he isn't essential any more
	If Self.GetRace() == GetWerewolfRace() && !Self.IsDead() && Self.GetActorBase().IsEssential()
		bTransformed = True
		bRaceSwapped = True
		Self.GetActorBase().SetEssential(False)
	EndIf
EndEvent

Event OnEnterBleedout()
	; Enderal AllTogether: his werewolf form came from a party member's game before he went down here, so the second
	; phase already ran there. Going down in it means he's beaten: no second refill of his health.
	If !bTransformed && Self.GetRace() == GetWerewolfRace()
		bTransformed = True
		bRaceSwapped = True
		Self.KillEssential()
		Return
	EndIf
	If !bTransformed
		bTransformed = True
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
		Self.GetActorBase().SetEssential(False)
		; the spell's script swapped the race 10 seconds in at the latest, if the idle never sent its SetRace event
		Utility.Wait(7.0)
		SwapRace()
	EndIf
EndEvent

; Enderal AllTogether: this used to be WerewolfChange_Arveldhiin.Cast(Self, Self). That spell also carries a werewolf
; type effect, which makes Skyrim Together sync his animations as a werewolf's the moment it lands, seconds before
; SetRace actually changes his body: his animation broke on every game. The spell's script did only this, so it runs
; here instead, and the new race is shared so the party's games swap their copy at the same moment.
Function Transform()
	If Self.GetRace() == GetWerewolfRace()
		Return
	EndIf
	Self.EquipItem(Game.GetFormFromFile(0x000F6002, "Skyrim.esm") as Armor, False, True) ; ArmorFXWerewolfTransitionSkin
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

; Enderal AllTogether: runs however he became a werewolf: here, or on a party member's game (ApplySharedRace), which can
; land in the middle of the transform idle here, and after which its SetRace event may never come.
Event OnRaceSwitchComplete()
	If Self.GetRace() != GetWerewolfRace()
		Return
	EndIf
	bRaceSwapped = True
	EndTransform()
	If !bTransformed ; the second phase didn't run on this game: he isn't essential in it any more either
		bTransformed = True
		Self.GetActorBase().SetEssential(False)
	EndIf
EndEvent

Function EndTransform()
	Self.UnregisterForAnimationEvent(Self, "SetRace")
	Armor kSkin = Game.GetFormFromFile(0x000F6002, "Skyrim.esm") as Armor
	If kSkin && Self.GetItemCount(kSkin) > 0
		Self.RemoveItem(kSkin, 1, True, None)
	EndIf
EndFunction

Event OnDeath(Actor akKiller)
	; Enderal AllTogether: Skyrim Together only passes on a death from the game that runs his AI. Each game raises his
	; health for the second phase on its own, so a partner's copy could reach 0 first: it died there while he kept
	; fighting on the other game, a corpse running around. A death in the werewolf phase now kills him on every game.
	; (Not in the first phase: there he only goes into bleedout, and a copy that died early must not skip the second.)
	If EnderalAllTogether.IsLoaded() && Self.GetRace() == GetWerewolfRace()
		EnderalAllTogether.ShareValue("npcdead:" + Self.GetFormID(), 1)
	EndIf
	If !NQ29.IsRunning()
		NQ29.SetCurrentStageID(5)
	EndIf
	NQ29.SetObjectiveDisplayed(__Config_iObjectiveIndex, True, False)
	NQ29.SetObjectiveCompleted(__Config_iObjectiveIndex, True)
	NQ29_MythicalCreaturesSlain.SetValue(NQ29_MythicalCreaturesSlain.GetValue() + 1)
	NQ29.UpdateCurrentInstanceGlobal(NQ29_MythicalCreaturesSlain)
	Int CurrentCount = NQ29_MythicalCreaturesSlain.GetValueInt()
	If CurrentCount >= NQ29_MythicalCreaturesMax.GetValueInt()
		NQ29.SetObjectiveCompleted(0, True)
		NQ29.SetCurrentStageID(10)
	Else
		NQ29.SetObjectiveCompleted(0, False)
		NQ29.SetObjectiveDisplayed(0, True, True)
	EndIf
EndEvent
