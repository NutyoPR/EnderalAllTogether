Scriptname _00E_NQ03_SkullSphereSC extends ObjectReference  

Event OnActivate(ObjectReference akActionRef)
	; Enderal AllTogether: Skyrim Together replays this activation on the other games with the user's copy as the
	; activator; only the player who really used it may run it, or it would act on whoever is local there.
	If akActionRef != Game.GetPlayer()
		Return
	EndIf
	If EATTakenByParty(False) ; a partner used it first (disabled now; deleted once the activation is over)
		Return
	EndIf
	
	If NQ03.GetCurrentStageID() == 30 && !PlayerREF.IsInCombat() && !bInteracting
		bInteracting = true
		If (GameHour.GetValue() >= 20) || (GameHour.GetValue() < 5)
			
			int iButton = _00E_NQ03_MasterSkullBox.Show()
			
			if iButton == 0
				; Enderal AllTogether: one use counts for everyone, once. The shared value is this game's "claimed" flag too,
				; set before the reward, so a double click or a reconnect never pays twice; the others get the reward from
				; EnderalAllTogether.OnShared -> RewardFromParty.
				If EnderalAllTogether.IsLoaded()
					If EATTakenByParty(False) ; a partner's use arrived while the box was open
						bInteracting = false
						Return
					EndIf
					EnderalAllTogether.ShareValue("skullsphere:" + Self.GetFormID(), 1)
				EndIf
				_00E_MagicRandomM.Play(PlayerREF)
				AlchArmorMagickaFXS.Play(PlayerREF)
				FadeToBlackAndBackIMOD.Apply()
				Lernpunkte.SetValueInt(Lernpunkte.GetValueInt() + 2)
				_00E_EPHandler.GiveEP(75)
				PlayerREF.AddItem(_01E_CraftingPlan_01EUNI_SchattenfingerForged, 1)
				PlayerREF.RemoveItem(_00E_MasterTeacher, 1)
				_00E_MQP03_sLearningPointGained.Show(2)
				Utility.Wait(2)
				AlchArmorMagickaFXS.Stop(PlayerREF)
				Steam.UnlockAchievement("END_MASTER_SKULL_01")
				Self.Delete()
			EndIf
		Else
			_00E_MQ07_sWaitUntilNightfall.Show()
		EndIf
		bInteracting = false
	EndIf
	
EndEvent

bool bInteracting = false
bool bEATGone = false

; Enderal AllTogether: a partner used the sphere. Covers a game that wasn't in the cell when it happened, and a sphere the
; quest enables again later.
Event OnLoad()
	EATTakenByParty(True)
EndEvent

Event OnCellAttach()
	EATTakenByParty(True)
EndEvent

; True (and the sphere disabled, deleted if abDelete) when the party already used it.
Bool Function EATTakenByParty(Bool abDelete)
	If !EnderalAllTogether.IsLoaded() || EnderalAllTogether.GetSharedValue("skullsphere:" + Self.GetFormID(), 0) != 1
		Return False
	EndIf
	If !bEATGone
		Self.Disable()
		If abDelete
			bEATGone = True ; OnLoad and OnCellAttach both get here: delete once
			Self.Delete()
		EndIf
	EndIf
	Return True
EndFunction

; A partner used the sphere (called by EnderalAllTogether.OnShared, once per game: the shared value only arrives as a
; change once). The sphere goes, and this player gets the same reward.
Function TakenByParty()
	EATTakenByParty(True)
	RewardFromParty()
EndFunction

Function RewardFromParty() global
	Actor kPlayer = Game.GetPlayer()
	GlobalVariable kPoints = Game.GetFormFromFile(0x00031ACB, "Skyrim.esm") as GlobalVariable ; Lernpunkte
	MiscObject kPlan = Game.GetFormFromFile(0x0004326E, "Skyrim.esm") as MiscObject ; _01E_CraftingPlan_01EUNI_SchattenfingerForged
	MiscObject kTeacher = Game.GetFormFromFile(0x000151DC, "Skyrim.esm") as MiscObject ; _00E_MasterTeacher
	Message kGained = Game.GetFormFromFile(0x00037171, "Skyrim.esm") as Message ; _00E_MQP03_sLearningPointGained
	If kPoints
		kPoints.SetValueInt(kPoints.GetValueInt() + 2)
	EndIf
	_00E_EPHandler.GiveEP(75)
	If kPlan
		kPlayer.AddItem(kPlan, 1)
	EndIf
	If kTeacher && kPlayer.GetItemCount(kTeacher) > 0
		kPlayer.RemoveItem(kTeacher, 1)
	EndIf
	If kGained
		kGained.Show(2)
	EndIf
EndFunction

Actor Property PlayerREF Auto

_00E_NQ03_Functions Property NQ03 Auto

EffectShader Property AlchArmorMagickaFXS Auto

Sound Property _00E_MagicRandomM Auto

MiscObject Property _00E_MasterTeacher Auto
MiscObject Property _01E_CraftingPlan_01EUNI_SchattenfingerForged Auto

Message Property _00E_NQ03_MasterSkullBox Auto
Message Property _00E_MQP03_sLearningPointGained Auto
Message Property _00E_MQ07_sWaitUntilNightfall Auto

GlobalVariable Property GameHour Auto
GlobalVariable Property Lernpunkte Auto

ImageSpaceModifier Property FadeToBlackAndBackIMOD Auto