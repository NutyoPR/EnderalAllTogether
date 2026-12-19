;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 1
Scriptname TIF__000753D5 Extends TopicInfo Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0(ObjectReference akSpeakerRef)
Actor akSpeaker = akSpeakerRef as Actor
;BEGIN CODE
If GetOwningQuest().GetCurrentStageID() >= 15
	; Enderal AllTogether: a line's fragment runs only on the game of the player who spoke, so the boat to Kor took them
	; alone. The party comes along, as on Myrad or the Ark signposts.
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ShareTravel(NQ07.LandingMarkerKor)
	EndIf
	NQ07.MovePlayerToKor()
Else
	GetOwningQuest().SetCurrentStageID(15)
EndIf
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

_00E_NQ07_Functions Property NQ07 Auto
