Scriptname _00E_MQ11a_SC19_letterScript extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	if !Done
		MQ11a.SetObjectiveCompleted(56)
		MQ11a.SetObjectiveDisplayed(55)
		Done = True
	EndIf

EndEvent

bool Done
Quest Property MQ11a Auto

Bool STR_ReadPending = False ; EAT
