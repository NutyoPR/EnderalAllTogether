Scriptname _00E_FS_NQ06_UpdateCounterOnRead extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	if !bDone
		bDone = true
		FS_NQ06.UpdateClues()
	endif
	

EndEvent

bool bDone

_00E_FS_NQ06_Functions Property FS_NQ06 Auto

Bool STR_ReadPending = False ; EAT
