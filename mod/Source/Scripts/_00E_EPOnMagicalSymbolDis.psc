Scriptname _00E_EPOnMagicalSymbolDis extends ObjectReference
{To be put onto a magical symbol and its light}

import math

;=====================================================================================
;              							 EVENTS
;=====================================================================================

Event OnActivate(ObjectReference akActionRef)

	if DoOnce == False
		Self.Disable()
		Self.DisableLinkChain()
		DoOnce = True
	EndIf

	; Enderal AllTogether: not if a party member's take of it is already in, on its way to removing it here (their
	; reward comes with it, RewardFromParty).
	if akActionRef == Game.GetPlayer() && !(EnderalAllTogether.IsLoaded() && EnderalAllTogether.GetSharedValue("magsym:" + Self.GetFormID(), -1) >= 0)

		_00E_MagicalSymbolsGlobalCollected.SetValue(_00E_MagicalSymbolsGlobalCollected.GetValueInt() + 1)
		_00E_Levelsystem_MagicalSymbolCollected.Show(_00E_MagicalSymbolsGlobalCollected.GetValueInt(), 100)
		_00E_MagicalSymbolSound.Play(Game.GetPlayer())
		Self.GetLinkedRef().disable()
		self.disable()
		int EXPBonus = (_00E_MagicalSymbolsGlobalCollected.GetValueInt() * 2)
		_00E_EPHandler.GiveEp(RewardExp+EXPBonus)

		If _00E_MagicalSymbolsGlobalCollected.GetValueInt() == 100
			Steam.UnlockAchievement("END_FETCHQUEST_01")
		EndIf

		; Enderal AllTogether: the symbol is gone for the party, and each party member gets the same reward
		; (EnderalAllTogether.OnShared -> RewardFromParty). The count comes with it (count * 100000 + EP): the synced
		; _00E_MagicalSymbolsGlobalCollected can arrive a moment later.
		If EnderalAllTogether.IsLoaded()
			EnderalAllTogether.ShareValue("magsym:" + Self.GetFormID(), _00E_MagicalSymbolsGlobalCollected.GetValueInt() * 100000 + RewardExp)
		EndIf

	endIf

endEvent

event OnLoad()

	; Enderal AllTogether: a party member took this symbol while you were elsewhere
	If !DoOnce && EnderalAllTogether.IsLoaded() && EnderalAllTogether.GetSharedValue("magsym:" + Self.GetFormID(), -1) >= 0
		TakenByParty()
		Return
	EndIf

	_00E_MagicLigthShader.play(self as objectReference)

endEvent

event OnUnload()

	_00E_MagicLigthShader.stop(self as objectReference)

endEvent

;=====================================================================================
;              					 ENDERAL ALLTOGETHER
;=====================================================================================

; A party member took this symbol: remove it here without a second reward (that comes from RewardFromParty).
Function TakenByParty()
	If !DoOnce
		DoOnce = True
		_00E_MagicLigthShader.stop(self as objectReference)
		Self.DisableLinkChain()
		Self.Disable()
	EndIf
EndFunction

; A party member took a magical symbol (called by EnderalAllTogether.OnShared). Symbols aren't persistent, so the
; reward can't depend on the symbol being loaded here: its forms are looked up instead. aiCount: the party's count with
; this symbol (0 from an older version: the synced count here).
Function RewardFromParty(Int aiRewardExp, Int aiCount = 0) global
	GlobalVariable kCollected = Game.GetFormFromFile(0x0003CAE8, "Skyrim.esm") as GlobalVariable ; _00E_MagicalSymbolsGlobalCollected
	Message kMessage = Game.GetFormFromFile(0x00040A7A, "Skyrim.esm") as Message ; _00E_Levelsystem_MagicalSymbolCollected
	Sound kSound = Game.GetFormFromFile(0x0003CAE6, "Skyrim.esm") as Sound ; _00E_MagicalSymbolSound
	If !kCollected
		Return
	EndIf
	Int iCount = aiCount
	If iCount <= 0
		iCount = kCollected.GetValueInt()
	EndIf
	If kMessage
		kMessage.Show(iCount, 100)
	EndIf
	If kSound
		kSound.Play(Game.GetPlayer())
	EndIf
	_00E_EPHandler.GiveEp(aiRewardExp + iCount * 2)
	If iCount == 100
		Steam.UnlockAchievement("END_FETCHQUEST_01")
	EndIf
EndFunction

;=====================================================================================
;              							 PROPERTIES
;=====================================================================================

Int Property RewardExp auto
Bool DoOnce = false

GlobalVariable Property _00E_MagicalSymbolsGlobalCollected Auto

Sound Property _00E_MagicalSymbolSound Auto

Message Property _00E_Levelsystem_MagicalSymbolCollected Auto

EffectShader Property _00E_MagicLigthShader Auto
