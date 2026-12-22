Scriptname _00E_NQ_G_04_ReadContractEvent extends ObjectReference  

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
	
	if !bDone
		NQ_G_04.bContractRead = true
		bDone = true
	Endif
	
endEvent

bool bDone

_00E_NQ_G_04_Functions Property NQ_G_04 Auto

Bool STR_ReadPending = False ; EAT
