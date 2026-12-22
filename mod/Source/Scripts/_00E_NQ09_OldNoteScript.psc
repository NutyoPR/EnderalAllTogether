Scriptname _00E_NQ09_OldNoteScript extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False
	if ( NQ09.GetCurrentStageID() < 30 ) 
		NQ09.SetCurrentStageID(28)	
	endif
EndEvent

Quest property NQ09 auto

Bool STR_ReadPending = False ; EAT
