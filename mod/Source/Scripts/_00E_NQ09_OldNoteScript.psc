Scriptname _00E_NQ09_OldNoteScript extends ObjectReference  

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
	if ( NQ09.GetCurrentStageID() < 30 ) 
		NQ09.SetCurrentStageID(28)	
	endif
EndEvent

Quest property NQ09 auto

Bool STR_ReadPending = False ; EAT
