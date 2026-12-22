Scriptname _00E_NQ_G_03_OnReadLetter extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False
	
	if !bDone
		NQ_G_03.bLetterOpened = true
		 bDone = true
	Endif
	
endEvent

bool bDone

_00E_NQ_G_03_Functions Property NQ_G_03 Auto

Bool STR_ReadPending = False ; EAT
