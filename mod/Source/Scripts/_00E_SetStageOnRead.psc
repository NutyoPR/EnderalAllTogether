Scriptname _00E_SetStageOnRead extends ObjectReference  


Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

If !bDone
	QuestToSet.SetCurrentStageID(__Config_iDesiredStage)
	bDone = True
EndIf
	
EndEvent

bool bDone

Quest Property QuestToSet Auto
int Property __Config_iDesiredStage Auto

Bool STR_ReadPending = False ; EAT
