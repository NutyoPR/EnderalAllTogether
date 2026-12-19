Scriptname _00E_MQ11c_KetaronStealScript extends ObjectReference

Event OnActivate(ObjectReference akActionRef)
	; Enderal AllTogether: Skyrim Together replays a player's activation on the other games, with that player's character
	; as the activator: Ketaron took the item from whoever played on that game too. Only from the player who used it.
	If akActionRef != Game.GetPlayer()
		Return
	EndIf

	Debug.Notification("Activated")
	Game.GetPlayer().RemoveItem(self, 1)
EndEvent
