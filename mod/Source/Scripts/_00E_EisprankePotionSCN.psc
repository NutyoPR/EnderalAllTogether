Scriptname _00E_EisprankePotionSCN extends activemagiceffect

Event OnEffectStart(Actor akTarget, Actor akCaster)

	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf

	; EAT: one icecap is +1 carry weight for everyone: a party counter, applied once on every game.
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.AddSharedCount("count:icecaps", 1)
		EnderalAllTogether.ApplyIcecaps()
		Return
	EndIf

	akTarget.ModActorValue("CarryWeight", 1)

	_00E_CarryWeightEispranke.Show(akTarget.GetActorValue("CarryWeight"))

EndEvent

Message Property _00E_CarryWeightEispranke  Auto  
