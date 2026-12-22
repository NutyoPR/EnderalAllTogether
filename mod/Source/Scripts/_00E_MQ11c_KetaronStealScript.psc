Scriptname _00E_MQ11c_KetaronStealScript extends ObjectReference

Event OnActivate(ObjectReference akActionRef)
	If akActionRef != Game.GetPlayer() ; EAT: only on the game of the player who used it, not where Skyrim Together replays it
		Return
	EndIf

	Debug.Notification("Activated")
	Game.GetPlayer().RemoveItem(self, 1)
EndEvent
