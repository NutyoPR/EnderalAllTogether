;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 29
Scriptname SF_MQP02_SC4_VeiledWomanAppe_0007BBCF Extends Scene Hidden

;BEGIN FRAGMENT Fragment_28
Function Fragment_28()
;BEGIN CODE
MQP02.SetObjectiveDisplayed(10)
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_0
Function Fragment_0()
;BEGIN CODE
_00E_Func_AIWalk.PlayerAIWalk(False)
ReleaseIfOver()
MQP02.SetObjectiveCompleted(10)
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_8
Function Fragment_8()
;BEGIN CODE
MQP02.EnableVeiledWoman()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_10
Function Fragment_10()
;BEGIN CODE
MQP02.OpenDoorAndStartMusic()
ReleaseIfOver()
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

_00E_MQP02_Functions Property MQP02 Auto

; Enderal AllTogether: phases 2 and 5 hand the player to the AI (PlayerAIWalk: controls off, walked by a package), and only
; stage 105 (RocioKillPlayer) gives the controls back. Stage 105 comes from a line in the next scene, on the leader's game,
; and reaches every game: a member whose own copy of this scene runs behind was put back on the AI walk after stage 105
; had freed them, and stayed on it. The walk itself still runs as before; it is only ended when the party is past it.
Function ReleaseIfOver()
	If MQP02.GetStageDone(105)
		_00E_Func_AIWalk.PlayerAIWalkStop()
	EndIf
EndFunction
