Scriptname _00E_FS_Affinity_DrifterSC extends activemagiceffect  

GlobalVariable Property _00E_FS_Theriantrophist_MaxChymikums Auto
Perk Property _00E_Affinity_AbDrifterPerk_BoostChymikumEffectiveness Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_FS_Theriantrophist_MaxChymikums.SetValue(_00E_FS_Theriantrophist_MaxChymikums.GetValueInt() + 1)
	Game.GetPlayer().AddPerk(_00E_Affinity_AbDrifterPerk_BoostChymikumEffectiveness)
Endevent

Event OnEffectFinish(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	_00E_FS_Theriantrophist_MaxChymikums.SetValue(_00E_FS_Theriantrophist_MaxChymikums.GetValueInt() - 1)
	Game.GetPlayer().RemovePerk(_00E_Affinity_AbDrifterPerk_BoostChymikumEffectiveness)
Endevent