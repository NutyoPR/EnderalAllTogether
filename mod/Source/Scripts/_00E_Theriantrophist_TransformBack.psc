Scriptname _00E_Theriantrophist_TransformBack extends activemagiceffect  

_FS_TheriantrophistControlQuest Property controlQuest Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akCaster != Game.GetPlayer() ; EAT: only on the caster's game, not where Skyrim Together replays it
		Return
	EndIf
	controlQuest.playerWhileTransformed.TransformBackIfTransformed()
Endevent
