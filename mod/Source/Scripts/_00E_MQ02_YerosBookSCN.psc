Scriptname _00E_MQ02_YerosBookSCN extends ObjectReference  

Quest Property _00E_MQ02_TheVoid Auto

Event OnCellAttach()
	
	If Self.Is3DLoaded()
		Self.SetMotionType(4)
	EndIf
	
EndEvent

Event OnActivate(ObjectReference akActionRef)

if akActionRef == Game.GetPlayer()
	Self.SetMotionType(1)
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
		_00E_MQ02_TheVoid.SetCurrentStageID(120)
endEvent

Bool STR_ReadPending = False ; EAT
