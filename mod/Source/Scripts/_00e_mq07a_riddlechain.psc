Scriptname _00e_mq07a_riddlechain extends ObjectReference

_00E_MQ07a_Functions Property MQ07a Auto
Message Property _00E_MQ07a_sRChainNothingHappens Auto
Sound Property OBJDwemerRepositoryDoorM Auto
GlobalVariable Property MQ07a_BookRiddle Auto

Bool Solved

Event OnInit()
	BlockActivation(True)
EndEvent

Event OnUpdate()
	Game.EnablePlayerControls()
	Game.SetPlayerAIDriven(False)
EndEvent

Event OnActivate(ObjectReference akActionRef)
	If !Solved
		Actor akActor = akActionRef as Actor
		Activate(akActor, True)

		If akActionRef != Game.GetPlayer() ; EAT: only on the game of the player who used it, not where Skyrim Together replays it
			Return
		EndIf

		If MQ07a_BookRiddle.GetValueInt() < 4
			_00E_MQ07a_sRChainNothingHappens.Show()
			Game.EnablePlayerControls()
			Game.SetPlayerAIDriven(False)
		ElseIf MQ07a_BookRiddle.GetValueInt() >= 4
			Game.DisablePlayerControls(True, True, False, False, False, True, True, False, 0)
			Game.SetPlayerAIDriven(True)
			Solved = True
			Utility.Wait(2)
			OBJDwemerRepositoryDoorM.Play(self)
			MQ07a.SetCurrentStageID(95)
			Game.SetPlayerAIDriven(False)
		EndIf
		RegisterForSingleUpdate(15)
	EndIf
EndEvent
