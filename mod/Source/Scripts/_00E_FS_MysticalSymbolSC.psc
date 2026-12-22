Scriptname _00E_FS_MysticalSymbolSC extends ObjectReference

import math

;=====================================================================================
;              							 EVENTS
;=====================================================================================

Event OnActivate(ObjectReference akActionRef)

	if DoOnce == False
		If objLight
			objLight.Delete()
			objLight = None
		EndIf
		Self.Disable()
		DoOnce = True
	EndIf

	; Enderal AllTogether: not if a party member's take of it is already in, on its way to removing it here (their
	; reward comes with it, RewardFromParty).
	if akActionRef == Game.GetPlayer() && !(EnderalAllTogether.IsLoaded() && EnderalAllTogether.GetSharedValue("mystsym:" + Self.GetFormID(), -1) >= 0)

		_00E_FS_MysticalSymbolsGlobalCollected.SetValue(_00E_FS_MysticalSymbolsGlobalCollected.GetValueInt() + 1)
		_00E_FS_Levelsystem_MysticalSymbolCollected.Show(_00E_FS_MysticalSymbolsGlobalCollected.GetValueInt(), _00E_FS_MysticalSymbolsGlobalTotal.GetValueInt())
		_00E_MagicalSymbolSound.Play(Game.GetPlayer())
		If objLight
			objLight.Delete()
			objLight = None
		EndIf
		self.disable()
		int EXPBonus = (_00E_FS_MysticalSymbolsGlobalCollected.GetValueInt() * 2)
		_00E_EPHandler.GiveEp(RewardExp+EXPBonus)

		If _00E_FS_MysticalSymbolsGlobalCollected.GetValueInt() == 15
			Steam.UnlockAchievement("END_FETCHQUEST_02")
		EndIf

		; Enderal AllTogether: the symbol is gone for the party, and each party member gets the same reward
		; (EnderalAllTogether.OnShared -> RewardFromParty). The count comes with it (count * 100000 + EP): the synced
		; _00E_FS_MysticalSymbolsGlobalCollected can arrive a moment later.
		If EnderalAllTogether.IsLoaded()
			EnderalAllTogether.ShareValue("mystsym:" + Self.GetFormID(), _00E_FS_MysticalSymbolsGlobalCollected.GetValueInt() * 100000 + RewardExp)
		EndIf

	endIf

endEvent

event OnLoad()

	; Enderal AllTogether: a party member took this symbol while you were elsewhere
	If !DoOnce && EnderalAllTogether.IsLoaded() && EnderalAllTogether.GetSharedValue("mystsym:" + Self.GetFormID(), -1) >= 0
		TakenByParty()
		Return
	EndIf

	objLight = Self.PlaceAtMe(_00E_FS_MysticalSymbolLight)

endEvent

event OnUnload()

	If objLight
		objLight.Delete()
		objLight = None
	EndIf

endEvent

;=====================================================================================
;              					 ENDERAL ALLTOGETHER
;=====================================================================================

; A party member took this symbol: remove it here without a second reward (that comes from RewardFromParty).
Function TakenByParty()
	If !DoOnce
		DoOnce = True
		If objLight
			objLight.Delete()
			objLight = None
		EndIf
		Self.Disable()
	EndIf
EndFunction

; A party member took a mystical symbol (called by EnderalAllTogether.OnShared). Symbols aren't persistent, so the
; reward can't depend on the symbol being loaded here: its forms are looked up instead. aiCount: the party's count with
; this symbol (0 from an older version: the synced count here).
Function RewardFromParty(Int aiRewardExp, Int aiCount = 0) global
	GlobalVariable kCollected = Game.GetFormFromFile(0x0002E5AE, "Enderal - Forgotten Stories.esm") as GlobalVariable ; _00E_FS_MysticalSymbolsGlobalCollected
	GlobalVariable kTotal = Game.GetFormFromFile(0x0002E5AF, "Enderal - Forgotten Stories.esm") as GlobalVariable ; _00E_FS_MysticalSymbolsGlobalTotal
	Message kMessage = Game.GetFormFromFile(0x0002E5B1, "Enderal - Forgotten Stories.esm") as Message ; _00E_FS_Levelsystem_MysticalSymbolCollected
	Sound kSound = Game.GetFormFromFile(0x0003CAE6, "Skyrim.esm") as Sound ; _00E_MagicalSymbolSound
	If !kCollected
		Return
	EndIf
	Int iCount = aiCount
	If iCount <= 0
		iCount = kCollected.GetValueInt()
	EndIf
	If kMessage && kTotal
		kMessage.Show(iCount, kTotal.GetValueInt())
	EndIf
	If kSound
		kSound.Play(Game.GetPlayer())
	EndIf
	_00E_EPHandler.GiveEp(aiRewardExp + iCount * 2)
	If iCount == 15
		Steam.UnlockAchievement("END_FETCHQUEST_02")
	EndIf
EndFunction

;=====================================================================================
;              							 PROPERTIES
;=====================================================================================

ObjectReference Property objLight Auto Hidden

Int Property RewardExp auto
Bool DoOnce = false

GlobalVariable Property _00E_FS_MysticalSymbolsGlobalCollected Auto
GlobalVariable Property _00E_FS_MysticalSymbolsGlobalTotal Auto

Light Property _00E_FS_MysticalSymbolLight Auto

Sound Property _00E_MagicalSymbolSound Auto

message Property _00E_FS_Levelsystem_MysticalSymbolCollected Auto
