Scriptname _00e_fs_dismantle_workbench extends ObjectReference

Actor Property PlayerREF Auto
ObjectReference Property _00E_RemoveAllItems_TrashContainer Auto

Event OnInit()
	BlockActivation(True)
EndEvent

Event OnActivate(ObjectReference akActionRef)
	If akActionRef != PlayerREF ; EAT: only on the game of the player who used it, not where Skyrim Together replays it
		Return
	EndIf

	Weapon rightHand = PlayerREF.GetEquippedWeapon(False)
	Weapon leftHand = PlayerREF.GetEquippedWeapon(True)
	If rightHand || leftHand
		_00E_RemoveAllItems_TrashContainer.RemoveAllItems()
		If rightHand == leftHand
			_00E_RemoveAllItems_TrashContainer.AddItem(rightHand, 2, True)
		Else
			If rightHand
				_00E_RemoveAllItems_TrashContainer.AddItem(rightHand, 1, True)
			EndIf
			If leftHand
				_00E_RemoveAllItems_TrashContainer.AddItem(leftHand, 1, True)
			EndIf
		EndIf
	EndIf
	Game.EnablePlayerControls()
	Activate(PlayerREF, True)
	If rightHand || leftHand
		While !Game.IsLookingControlsEnabled()
			Utility.Wait(0.5)
		EndWhile
		_00E_RemoveAllItems_TrashContainer.RemoveAllItems()
	EndIf
EndEvent
