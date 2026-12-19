;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 5
Scriptname SF_NQ26_SC2_00149823 Extends Scene Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0()
;BEGIN CODE
GetOwningQuest().SetCurrentStageID(35)
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_4
Function Fragment_4()
;BEGIN CODE
GetOwningQuest().SetCurrentStageID(60)
Game.GetPlayer().PlayIdle(IdleWalkingCameraEnd)
NQ26.Reactivate()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_2
Function Fragment_2()
;BEGIN CODE
Game.ShowFirstPersonGeometry(False)
Game.SetPlayerAIDriven(True)
Game.DisablePlayerControls(True, True, True, True, True, True, True, True, 0)
Game.ForceFirstPerson()
Game.GetPlayer().PlayIdle(IdleWalkingCameraStart)
ReleaseIfOver()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_1
Function Fragment_1()
;BEGIN CODE
GetOwningQuest().SetCurrentStageID(55)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

_00E_NQ26_QuestFunctions Property NQ26 Auto
Idle Property IdleWalkingCameraEnd Auto
Idle Property IdleWalkingCameraStart Auto

; Enderal AllTogether: phase 4's end takes the controls and puts the player on the AI with the walking camera, and only
; stage 70 (PortPahtira) gives them back. Stage 70 comes from the next scene on the leader's game and reaches every game:
; a member whose own copy of this scene runs behind was locked after stage 70 had freed them, and stayed locked. The lock
; still runs as before; it is only lifted when the party is past it.
Function ReleaseIfOver()
	If GetOwningQuest().GetStageDone(70)
		Game.GetPlayer().PlayIdle(IdleWalkingCameraEnd)
		Game.SetPlayerAIDriven(False)
		Game.EnablePlayerControls()
		Game.ShowFirstPersonGeometry(True)
	EndIf
EndFunction
