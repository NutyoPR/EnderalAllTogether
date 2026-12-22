Scriptname _00E_WeAreSorrySC extends ObjectReference

Event OnRead()
	; EAT: unpaused menus run this while you read: wait for the book to close, once
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	While UI.IsMenuOpen("Book Menu")
		Utility.WaitMenuMode(0.2)
	EndWhile
	STR_ReadPending = False

	If !bDone
		Steam.UnlockAchievement("END_ARROW_01")
		bDone = true
	EndIf
	
EndEvent

bool bDone = false

Bool STR_ReadPending = False ; EAT
