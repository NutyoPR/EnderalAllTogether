;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 17
Scriptname SF_MQ13b_SC08_NexusTower_02_00138006 Extends Scene Hidden

;BEGIN FRAGMENT Fragment_5
Function Fragment_5()
;BEGIN CODE
MoveElevatorUp()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_0
Function Fragment_0()
;BEGIN CODE
MQ13b.SpawnCompanion()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_8
Function Fragment_8()
;BEGIN CODE
MQ13b.SetCurrentStageID(80)
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_16
Function Fragment_16()
;BEGIN CODE
MQ13b.SpawnYaela()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_3
Function Fragment_3()
;BEGIN CODE
MQ13b.MoveElevator()
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

_00E_MQ13b_Functions Property MQ13b Auto

; Enderal AllTogether: phase 6's end rides the elevator up (MoveElevatorUp): controls off, and the player slides 500 units
; up. Only stage 80 (FadeOutAndSC09: moves everyone to the top and turns the controls back on) ends it. The leader's game
; sets stage 80 at phase 7's end and it reaches every game, so a member whose own copy of the scene runs behind got the
; ride after stage 80 had already moved them to the top: stuck without controls, sliding up through the floor.
Function MoveElevatorUp()
	; The party is already at the top.
	If MQ13b.GetStageDone(80)
		Return
	EndIf

	MQ13b.MoveElevatorUp()

	; Stage 80 came during the ride's first second: nothing is left to turn the controls back on.
	If MQ13b.GetStageDone(80)
		Game.EnablePlayerControls()
	EndIf
EndFunction
