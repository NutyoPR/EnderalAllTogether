Scriptname _00_ComplexSetStageOnRead extends ObjectReference  

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	if !bDone
		
		If bSetStage
			__Config_QuestToSet.SetCurrentStageID(__Config_iStageToSet)
		EndIf
		
		If bDisplayObjective && !__Config_QuestToSet.IsObjectiveCompleted(__Config_iDisplayObjectiveIndex)
			__Config_QuestToSet.SetObjectiveDisplayed(__Config_iDisplayObjectiveIndex)
		EndIf
		
		If bCompleteObjective
			__Config_QuestToSet.SetObjectiveCompleted(__Config_iDisplayObjectiveIndex)
		EndIf
		
		bDone = True
	EndIf
		
EndEvent

bool bDone = False

bool Property bSetStage = True Auto
bool Property bDisplayObjective = True Auto
bool Property bCompleteObjective = False Auto

int Property __Config_iCompleteObjectiveIndex Auto
int Property __Config_iDisplayObjectiveIndex Auto
int Property __Config_iStageToSet Auto

Quest Property __Config_QuestToSet Auto

Bool STR_ReadPending = False ; EAT
