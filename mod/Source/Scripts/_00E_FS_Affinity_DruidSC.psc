Scriptname _00E_FS_Affinity_DruidSC extends activemagiceffect  

_FS_TheriantrophistControlQuest Property controlQuest Auto
Perk Property _00E_Affinity_AbDruidPerk_BoostElementalChymikumEffectiveness Auto
Explosion Property _00E_FS_Affinity_Druid_FrostnovaExp Auto

Event OnEffectStart(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	Game.GetPlayer().AddPerk(_00E_Affinity_AbDruidPerk_BoostElementalChymikumEffectiveness)
	controlQuest.GetAffinityControl().RegisterForDruidAffinityEvents(self)
EndEvent

Event OnEffectFinish(Actor akTarget, Actor akCaster)
	If akTarget != Game.GetPlayer() ; EAT: only for the player it's on, not their copy on the other games
		Return
	EndIf
	Game.GetPlayer().RemovePerk(_00E_Affinity_AbDruidPerk_BoostElementalChymikumEffectiveness)
	controlQuest.GetAffinityControl().UnRegisterForDruidAffinityEvents()
EndEvent

Function OnTransformToWolf()
	self.GetTargetActor().PlaceAtMe(_00E_FS_Affinity_Druid_FrostnovaExp)
EndFunction