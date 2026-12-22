Scriptname _00E_SetStageOnRead extends ObjectReference  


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
	QuestToSet.SetCurrentStageID(__Config_iDesiredStage)
	bDone = True
EndIf
	
EndEvent

bool bDone

Quest Property QuestToSet Auto
int Property __Config_iDesiredStage Auto

Bool STR_ReadPending = False ; EAT
