;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 60
Scriptname SF_MQ06_SC1_PlayerEncounters_000D24B7 Extends Scene Hidden

;BEGIN FRAGMENT Fragment_59
Function Fragment_59()
;BEGIN CODE
MQ06.DisableCharacters()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_34
Function Fragment_34()
;BEGIN CODE
StartVision()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_44
Function Fragment_44()
;BEGIN CODE
MQ06.FadeInNatara()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_43
Function Fragment_43()
;BEGIN CODE
MQ06.FadeInTealor()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_46
Function Fragment_46()
;BEGIN CODE
MQ06.FadeInCalia()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_0
Function Fragment_0()
;BEGIN CODE
MQ06.FadeBack()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_42
Function Fragment_42()
;BEGIN CODE
MQ06.FadeInKonstantin()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_39
Function Fragment_39()
;BEGIN CODE
; EAT: the gear goes to this game's own holder, not to the chest Skyrim Together syncs; SetUp's strip finds nothing
; left to move. Back after Calia (GearHold.cpp).
EnderalAllTogether.HoldGear(Game.GetPlayer())
MQ06.SetUp()
;END CODE
EndFunction
;END FRAGMENT

;BEGIN FRAGMENT Fragment_37
Function Fragment_37()
;BEGIN CODE
AllowIdleChatter.SetValue(0)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

GlobalVariable Property AllowIdleChatter Auto
_00E_MQ06_Functions Property MQ06 Auto

; Enderal AllTogether: phase 10's end starts the High One vision (TurnActorsTranslucent), and only stage 15 (EndVision)
; ends it, 4.1 s after the stage. Stage 15 comes from the leader's dialogue line, so in co-op it can reach a member's game
; before that game's own copy of the scene gets to phase 10's end (5 s late in the first 2026-12-19 test, 108 s in the
; second: the phase waits for Tealor, whom the leader's game moves). The vision then started after EndVision had removed it
; and stayed on for good, or, once that was guarded, never showed. The leader's game now shares the step: everyone in the
; room gets the vision when the leader does, once.
Function StartVision()
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ShareSceneStep("MQ06Vision") ; only the leader's game shares it
		EnderalAllTogether.MQ06StartVision(MQ06)
		Return
	EndIf

	; Without the plugin: as before.
	If MQ06.GetStageDone(15)
		Return
	EndIf
	MQ06.TurnActorsTranslucent()
	If MQ06.GetStageDone(20)
		MQ06._00E_MQ06_HighOneVisionLoop.Remove()
	EndIf
EndFunction
