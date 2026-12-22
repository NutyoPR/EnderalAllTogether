Scriptname _00E_FS_NQ02_PassagierbuchScript extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	If FS_NQ02.GetCurrentStageID() == 90
		FS_NQ02.SetCurrentStageID(100)
	ElseIf FS_NQ02.GetCurrentStageID() == 110
		FS_NQ02.SetCurrentStageID(120)
	EndIf

EndEvent

Quest Property FS_NQ02 Auto

Bool STR_ReadPending = False ; EAT
