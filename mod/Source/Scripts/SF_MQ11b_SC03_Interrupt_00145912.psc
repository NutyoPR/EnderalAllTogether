;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 9
Scriptname SF_MQ11b_SC03_Interrupt_00145912 Extends Scene Hidden

;BEGIN FRAGMENT Fragment_3
Function Fragment_3()
;BEGIN CODE
_00E_MQ11b_QuestFunctions MQ11bquest = GetOwningQuest() as _00E_MQ11b_QuestFunctions
MQ11bquest.SetCurrentStageID(190)
MQ11bquest.StartCombatAdila()
UnblockIfOver()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_8
Function Fragment_8()
;BEGIN CODE
StopTryingEnableBarrier()
(Game.GetPlayer() as _00E_PlayerFunctions).ResumeRandomHeadTracking()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_7
Function Fragment_7()
;BEGIN CODE
RegisterForSingleUpdate(0.25)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

ReferenceAlias Property Alias_Jespar Auto
_00E_MQ11b_QuestFunctions Property MQ11b Auto
ReferenceAlias Property Alias_Adila Auto
ReferenceAlias Property Alias_SC02_CaptiveMarker Auto

Bool bBarrierEnablePeriod = True

Function TryEnableBarrier()
	If !bBarrierEnablePeriod
		Return
	EndIf
	ObjectReference markerRef = Alias_SC02_CaptiveMarker.GetRef()
	If Alias_Jespar.GetRef().GetDistance(markerRef) <= 250.0 && Alias_Adila.GetRef().GetDistance(markerRef) <= 250.0
		If bBarrierEnablePeriod
			bBarrierEnablePeriod = False
			MQ11b.KnockPlayer()
		EndIf
	Else
		RegisterForSingleUpdate(0.25)
	EndIf
EndFunction

Event OnUpdate()
	TryEnableBarrier()
EndEvent

Function StopTryingEnableBarrier()
	If bBarrierEnablePeriod
		bBarrierEnablePeriod = False
		UnregisterForUpdate()
	EndIf
EndFunction

; Enderal AllTogether: starting the fight with Adila (StartCombatAdila) blocks and locks the escape door, and only stage 250
; (CompleteEverything) opens it again. Stage 250 comes from the leader's game and reaches every game: a member whose own
; copy of this scene runs behind had the door shut after stage 250 had opened it, for good.
Function UnblockIfOver()
	If MQ11b.GetStageDone(250)
		MQ11b.MQ11EscapeDoor.BlockActivation(False)
		MQ11b.MQ11EscapeDoor.Lock(False)
	EndIf
EndFunction
