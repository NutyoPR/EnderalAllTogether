Scriptname _00E_FS_NQR05_TharaelTalentBookSC extends activemagiceffect  

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf

	Game.GetPlayer().AddShout(_00E_FS_TharaelFireShout)
	Game.UnlockWord(_00E_FS_NQR05_TharaelWord_01)
	Game.TeachWord(_00E_FS_NQR05_TharaelWord_01)
	Game.UnlockWord(_00E_FS_NQR05_TharaelWord_02)
	Game.TeachWord(_00E_FS_NQR05_TharaelWord_02)	
	Game.UnlockWord(_00E_FS_NQR05_TharaelWord_03)
	Game.TeachWord(_00E_FS_NQR05_TharaelWord_03)
EndEvent

Shout Property _00E_FS_TharaelFireShout Auto

WordOfPower Property _00E_FS_NQR05_TharaelWord_01 Auto
WordOfPower Property _00E_FS_NQR05_TharaelWord_02 Auto
WordOfPower Property _00E_FS_NQR05_TharaelWord_03 Auto