Scriptname _00E_Erinnerungslehrbuch extends activemagiceffect   


Int Property Value = 1 Auto
GlobalVariable Property Talentpoints auto


Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf

	Talentpoints.SetValue(Talentpoints.GetValue() + Value)
	Game.GetPlayer().SetActorValue("dragonsouls", TalentPoints.GetValueInt())
	_00E_MQP03_sMemoryPointGained.Show(Value)
	
endEvent

Message Property _00E_MQP03_sMemoryPointGained Auto
_00E_NQ02_NewHorizons_Library Property NQ02 Auto