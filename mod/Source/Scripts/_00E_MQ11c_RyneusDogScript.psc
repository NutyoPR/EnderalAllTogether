Scriptname _00E_MQ11c_RyneusDogScript extends ReferenceAlias  

Event OnActivate(ObjectReference akActionRef)
	; Enderal AllTogether: Skyrim Together replays this activation on the other games with the user's copy as the
	; activator; only the player who really used it may run it, or it would act on whoever is local there. A partner
	; who used it takes the teddy for everyone: the dog changes and the container empties here too, without the stage
	; (Skyrim Together syncs it, and may already have: 125) and without the teddy (only the user gets it).
	If akActionRef != Game.GetPlayer()
		If EnderalAllTogether.IsLoaded() && EnderalAllTogether.IsOtherPlayer(akActionRef as Actor)
			Int iStage = MQ11c.GetCurrentStageID()
			If iStage == 120 || iStage == 125
				EATTeddyTaken(True)
			EndIf
		EndIf
		Return
	EndIf

if (MQ11c.GetCurrentStageID() == 120)
	;Game.GetPlayer().AddItem(_00E_MQ11c_RyneusTeddy, 1)
	Actor PlayerREF = Game.GetPlayer()
	MQ11cTeddyContainer.RemoveAllItems(PlayerREF, false, true)
	
	If PlayerREF.GetItemCount(_00E_MQ11c_RyneusTeddy) < 1
		PlayerREF.AddItem(_00E_MQ11c_RyneusTeddy, 1)
	EndIf
	
	_00E_NPCDogIdleWhineM.Play(Self.GetReference())
	MQ11c.SetCurrentStageID(125)
	Self.GetActorReference().SetOutfit(_00E_MQ11c_RyneusDogOutfit)
EndIf

EndEvent

; Enderal AllTogether: the teddy is gone on this game too. Also when the dog loads later (a partner took it while this
; game wasn't there, or the NPC's owner game put the old outfit back).
Event OnLoad()
	If EnderalAllTogether.IsLoaded() && MQ11c.GetCurrentStageID() >= 125
		EATTeddyTaken(False)
	EndIf
EndEvent

Function EATTeddyTaken(Bool abWhine)
	If MQ11cTeddyContainer && MQ11cTeddyContainer.GetNumItems() > 0
		MQ11cTeddyContainer.RemoveAllItems() ; to nobody
	EndIf
	Actor kDog = GetActorReference()
	If kDog
		; Always: Skyrim Together syncs what the dog wears, not its outfit record, so the old items can be back on it while
		; the record already says the new outfit.
		kDog.SetOutfit(_00E_MQ11c_RyneusDogOutfit)
		If abWhine
			_00E_NPCDogIdleWhineM.Play(kDog)
		EndIf
	EndIf
EndFunction

Quest Property MQ11c Auto
MiscObject Property _00E_MQ11c_RyneusTeddy Auto
Sound Property _00E_NPCDogIdleWhineM Auto
Outfit Property _00E_MQ11c_RyneusDogOutfit Auto
ObjectReference Property MQ11cTeddyContainer Auto
