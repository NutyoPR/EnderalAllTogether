Scriptname _00E_PrinceMithBookSC extends ObjectReference

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	If _00E_PrinzMithAchievement02Unlocked.GetValueInt() == 0
 		Steam.UnlockAchievement("END_PRINCE_MITH_02")
		_00E_PrinzMithAchievement02Unlocked.SetValueInt(1)
	EndIf
	
EndEvent

GlobalVariable Property _00E_PrinzMithAchievement02Unlocked Auto

Bool STR_ReadPending = False ; EAT
