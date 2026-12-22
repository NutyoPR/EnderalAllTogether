;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 7
Scriptname SF_MQ11b_SC04_AdilaCombat_001458FE Extends Scene Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0()
;BEGIN CODE
MQ11b.StartCombatAdila()
UnblockIfOver()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_6
Function Fragment_6()
;BEGIN CODE
MQ11b.DisableBarrier()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_2
Function Fragment_2()
;BEGIN CODE
MQ11b.SetCurrentStageID(195)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

_00E_MQ11b_QuestFunctions Property MQ11b Auto

; Enderal AllTogether: starting the fight with Adila (StartCombatAdila) blocks and locks the escape door, and only stage 250
; (CompleteEverything) opens it again. Stage 250 comes from the leader's game and reaches every game: a member whose own
; copy of this scene runs behind had the door shut after stage 250 had opened it, for good.
Function UnblockIfOver()
	If MQ11b.GetStageDone(250)
		MQ11b.MQ11EscapeDoor.BlockActivation(False)
		MQ11b.MQ11EscapeDoor.Lock(False)
	EndIf
EndFunction
