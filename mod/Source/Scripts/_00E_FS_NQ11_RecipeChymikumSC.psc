Scriptname _00E_FS_NQ11_RecipeChymikumSC extends ObjectReference

Event OnContainerChanged(ObjectReference akNewContainer, ObjectReference akOldContainer)
	
	If !bDoneFirstObjective && akNewContainer == PlayerREF && akOldContainer ==	FS_Theriantrophist_AlchemistCorpse
		bDoneFirstObjective = true
		FS_NQ11.SetObjectiveDisplayed(8)
	EndIf
	
EndEvent

Event OnRead()
	; EAT: wait for the book to close, once (unpaused menus run this while you read)
	If STR_ReadPending
		Return
	EndIf
	STR_ReadPending = True
	EnderalAllTogether.WaitForBookClosed()
	STR_ReadPending = False

	If !bDone
		bDone = true
		FS_NQ11.SetObjectiveCompleted(8)
		FS_NQ11.SetObjectiveDisplayed(15)
	EndIf

EndEvent

bool bDone = false
bool bDoneFirstObjective = false
Quest Property FS_NQ11 Auto
Actor Property PlayerREF Auto
Actor Property FS_Theriantrophist_AlchemistCorpse Auto

Bool STR_ReadPending = False ; EAT
