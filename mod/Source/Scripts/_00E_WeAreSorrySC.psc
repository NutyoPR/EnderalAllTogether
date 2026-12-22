Scriptname _00E_WeAreSorrySC extends ObjectReference

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	If !bDone
		Steam.UnlockAchievement("END_ARROW_01")
		bDone = true
	EndIf
	
EndEvent

bool bDone = false

Bool STR_ReadPending = False ; EAT
