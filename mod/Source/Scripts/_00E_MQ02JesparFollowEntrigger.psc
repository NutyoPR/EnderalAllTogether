Scriptname _00E_MQ02JesparFollowEntrigger extends ObjectReference

; Enderal AllTogether: the road boxes of the walk to Ark. Each game keeps its own _00E_MQ02_TravelState for its own
; player, which is left as it is: Jespar follows whichever game owns him in Skyrim Together (the leader while they are
; near him), and if he's handed to a partner, that partner's own state is the right one. Only the Ark branch changed:
; stage 160 locks the controls and teleports Jespar to the gate on every game, so only the leader's arrival sets it
; (see _00E_MQ02ArkTrigger).

Bool Property bIsStartBox Auto
GlobalVariable Property _00E_MQ02_TravelState Auto
WorldSpace Property Ark Auto
Actor Property PlayerREF Auto
Topic Property JesparDialogue_Misc_PlayerLeavesFollowTrigger Auto
Message Property _00E_JesparEntriggerStopNotif Auto
Topic Property JesparDialogue_Misc_PlayerReentersFollowTrigger Auto
Actor Property _00E_MC_JesparREF Auto
Message Property _00E_JesparEntriggerFollowNotif Auto
Quest Property MQ02 Auto
GlobalVariable Property CompanionIsTalking Auto

Event OnTriggerEnter(ObjectReference akActionRef)
	If akActionRef == PlayerREF
		SendEnterEvent()
	EndIf
EndEvent

Event OnTriggerLeave(ObjectReference akActionRef)
	If akActionRef == PlayerREF
		SendExitEvent()
	EndIf
EndEvent

Function SendEnterEvent()
	If MQ02.GetCurrentStageID() >= 140 && MQ02.GetCurrentStageID() < 160 && PlayerREF.GetWorldSpace() != Ark
		If _00E_MQ02_TravelState.GetValue() == 0
			_00E_MQ02_TravelState.SetValue(1)
			If !bIsStartBox
				If _00E_JesparEntriggerFollowNotif != None
					_00E_JesparEntriggerFollowNotif.Show()
				EndIf
				If CompanionIsTalking == None
					CompanionIsTalking = Game.GetForm(0x000250BB) as GlobalVariable
				EndIf
				If CompanionIsTalking.GetValueInt() == 0
					CompanionIsTalking.SetValueInt(1)
					_00E_MC_JesparREF.Say(JesparDialogue_Misc_PlayerReentersFollowTrigger)
				EndIf
			EndIf
		ElseIf _00E_MQ02_TravelState.GetValue() == 1
			_00E_MQ02_TravelState.SetValue(2)
		EndIf
		_00E_MC_JesparREF.EvaluatePackage()
	EndIf
	If PlayerREF.GetWorldSpace() == Ark && MQ02.GetCurrentStageID() > 140
		If !EnderalAllTogether.IsLoaded() || EnderalAllTogether.IsDesignatedPlayer()
			MQ02.SetCurrentStageID(160)
		EndIf
	EndIf
EndFunction

Function SendExitEvent()
	If MQ02.GetCurrentStageID() >= 140 && MQ02.GetCurrentStageID() < 160
		If _00E_MQ02_TravelState.GetValue() == 1
			_00E_MQ02_TravelState.SetValue(0)
			If _00E_JesparEntriggerStopNotif != None
				_00E_JesparEntriggerStopNotif.Show()
			EndIf
			If CompanionIsTalking == None
				CompanionIsTalking = Game.GetForm(0x000250BB) as GlobalVariable
			EndIf
			If CompanionIsTalking.GetValueInt() == 0
				CompanionIsTalking.SetValueInt(1)
				_00E_MC_JesparREF.Say(JesparDialogue_Misc_PlayerLeavesFollowTrigger)
			EndIf
		ElseIf _00E_MQ02_TravelState.GetValue() == 2
			_00E_MQ02_TravelState.SetValue(1)
		EndIf
		_00E_MC_JesparREF.EvaluatePackage()
	EndIf
EndFunction
