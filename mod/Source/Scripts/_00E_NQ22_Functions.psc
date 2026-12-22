Scriptname _00E_NQ22_Functions extends Quest


;=====================================================================================
;              							FUNCTIONS                  					 
;=====================================================================================
Function SpawnEnemy()
 
	NQ22_IshyianSpiritSpawnMarker.PlaceAtMe(FXDragonPriestLargeExplosion)
	; Enderal AllTogether: the stage that calls this runs on every game, and Skyrim Together shows each game's spawn
	; on all of them: one Ishyian spirit per player. Only the leader's game makes him (and runs his battle scene).
	If EnderalAllTogether.IsLoaded() && EnderalAllTogether.InCoop() && !EnderalAllTogether.IsDesignatedPlayer()
		Return
	EndIf
	Actor IshyianSpiritRef = NQ22_IshyianSpiritSpawnMarker.PlaceActorAtMe(_00E_NQ22_IshyianSpirit, 1)
	IshyianSpirit.ForceRefTo(IshyianSpiritRef)
	NQ22_S1_IshyianBattle.ForceStart()
	IshyianSpiritRef.StartCombat(PlayerREF)
 
EndFunction

Function EnableDeadApothecarius()

	NQ22_DeadApothecariusREF.Enable()

EndFunction

Function FinishQuest()
	
	int iAliases = Self.GetNumAliases()
	while iAliases
		iAliases -= 1
		ReferenceAlias aAlias = Self.GetNthAlias(iAliases) as ReferenceAlias
		aAlias.TryToClear()
	endwhile
	_00E_EPHandler.GiveEP(__Config_RewardEXP)
	Self.CompleteQuest()

EndFunction

;=====================================================================================
;              							PROPERTIES                  					 
;=====================================================================================
Actor Property PlayerREF Auto

Scene Property NQ22_S1_IshyianBattle Auto

ReferenceAlias Property IshyianSpirit Auto

ActorBase Property _00E_NQ22_IshyianSpirit Auto

Explosion Property FXDragonPriestLargeExplosion Auto

ObjectReference Property NQ22_IshyianSpiritSpawnMarker Auto
ObjectReference Property NQ22_DeadApothecariusREF Auto

int Property __Config_RewardEXP Auto
