Scriptname _00E_FS_NQ02_PassagierbuchScript extends ObjectReference  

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

	If FS_NQ02.GetCurrentStageID() == 90
		FS_NQ02.SetCurrentStageID(100)
	ElseIf FS_NQ02.GetCurrentStageID() == 110
		FS_NQ02.SetCurrentStageID(120)
	EndIf

EndEvent

Quest Property FS_NQ02 Auto

Bool STR_ReadPending = False ; EAT
