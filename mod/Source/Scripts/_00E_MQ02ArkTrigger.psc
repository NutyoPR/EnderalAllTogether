Scriptname _00E_MQ02ArkTrigger extends ObjectReference

; Enderal AllTogether: reaching Ark sets MQ02 stage 160, whose fragment locks the controls, teleports Jespar to the gate
; and starts his arrival scene. Skyrim Together replays the stage on every game, so a partner who got to Ark first
; froze the leader on the road while Jespar vanished from their side. Only the leader's arrival counts now (Jespar
; follows the leader); a partner who is ahead waits at the gate. The check comes before bDone, so a partner's walk
; through doesn't use the trigger up in case they become the leader later.

Actor Property PlayerRef Auto
Quest Property MQ02 Auto

Bool bDone

Event OnTriggerEnter(ObjectReference akActionRef)
	If akActionRef == PlayerRef && !bDone
		If EnderalAllTogether.IsLoaded() && !EnderalAllTogether.IsDesignatedPlayer()
			Return
		EndIf
		Int curStage = MQ02.GetCurrentStageID()
		If curStage >= 140
			bDone = True
			If curStage < 160
				MQ02.SetCurrentStageID(160)
			EndIf
		EndIf
	EndIf
EndEvent
