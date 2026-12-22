Scriptname _00E_NQ07_NoteSC extends ObjectReference  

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

	if NQ07.GetCurrentStageID() >= 10 && !bDone
		bDone = True
		NQ07.SetObjectiveDisplayed(22)
		NQ07_SisterKorrieREF.Enable()
		NQ07_SisterDeynaREF.Enable()
	EndIf
		
EndEvent

bool bDone

Actor Property PlayerREF Auto

_00E_NQ07_Functions Property NQ07 Auto

Actor Property NQ07_SisterDeynaREF Auto
Actor Property NQ07_SisterKorrieREF Auto

Bool STR_ReadPending = False ; EAT
