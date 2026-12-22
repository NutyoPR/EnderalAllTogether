Scriptname _00E_VisionControl extends Quest Hidden 

import Utility

int function _GetScriptVersion() Global
    return 1
endFunction

;/ Unused
function EndVision(bool ScenePlaying, Scene RunningScene = None)

	If PlayerREF.HasSpell(_00E_Vision_TimeSpell)
		PlayerREF.RemoveSpell(_00E_Vision_TimeSpell)
	ElseIf PlayerREF.HasSpell(_00E_Vision_NoTimeSpell)
		PlayerREF.RemoveSpell(_00E_Vision_NoTimeSpell)
	ElseIf PlayerREF.HasSpell(_00E_Vision_NoTimeSubtleSpell)
		PlayerREF.RemoveSpell(_00E_Vision_NoTimeSubtleSpell)
	EndIf
	If ScenePlaying == True && RunningScene.IsPlaying()
		RunningScene.Stop()
	EndIf
	PlayerREF.MoveTo(PlayerVisionStartMarker)

endFunction
/;

Function VisionEffectTimestop(bool bSilent = False, bool bCustomImod = False, bool bCustomMusic = False)

	If bCustomImod == False
		_00E_VisionStartTimestopIMOD.Apply()
		_00E_VisionImod.ApplyCrossFade(0.25)
	EndIf

	PlayerREF.AddSpell(_00E_Vision_TimeSpell, False)
	
	if !bCustomMusic
		_00E_SilenceAbruptHighPriority.Add()
	EndIf
	
	MagRacialBattlecryFire.Play(PlayerREF)
	fPlayerSpeedBeforeVision = PlayerREF.GetBaseActorValue("SpeedMult")
	PlayerREF.SetActorValue("SpeedMult", 35)
	UpdateSpeed(PlayerREF)
	
	VisionSound = 0
	If !bSilent
		VisionSound = _00E_VisionLPM.Play(PlayerREF)
	EndIf
	
	_00E_VisionShaderParticles.Apply(0.5)
	AudioCategoryFST.Mute()
	
	PlayerREF.SetGhost(True)
	
	PlayerVisionStartMarker = PlayerREF.PlaceAtMe(XMarker as form, 1, false, false)
	PlayerVisionFailsaveMarker.MoveTo(PlayerREF)
	Game.DisablePlayerControls(false, true, true, false, true, false, true, false)
	Game.ForceFirstPerson()
	Game.ShowFirstPersonGeometry(False)
	Wait(0.100000)
		
EndFunction

Function VisionEffectTimestopStop(bool bMovementHasBeenLocked = False)

	Game.DisablePlayerControls()
	AudioCategoryFST.UnMute()
	
	If !bMovementHasBeenLocked
		If PlayerVisionFailsaveMarker.GetDistance(PlayerREF) <= 1000
			PlayerREF.MoveTo(PlayerVisionStartMarker)
		Elseif PlayerVisionFailsaveMarker.GetDistance(PlayerREF) >= 1000
			PlayerREF.MoveTo(PlayerVisionFailsaveMarker)
		EndIf
	EndIf
	
	if VisionSound
		Sound.StopInstance(VisionSound)
		VisionSound = 0
	endif
	MAGConjurePortalClose.Play(PlayerREF)
	PlayerREF.RemoveSpell(_00E_Vision_TimeSpell)
	_00E_VisionShaderParticles.Remove(0.5)
	_00E_VisionEndImod.ApplyCrossFade(1)
	Wait(0.5)
	PlayerREF.SetActorValue("speedMult", fPlayerSpeedBeforeVision)
	
	If PlayerREF.GetActorValue("speedMult") < 50
		PlayerREF.SetActorValue("speedMult", 100)
	EndIf

	UpdateSpeed(PlayerREF)
	Game.EnablePlayerControls()
	Game.SetPlayerAIDriven(false)
	Game.ShowFirstPersonGeometry(True)
	_00E_SilenceAbruptHighPriority.Remove()
	PlayerREF.SetGhost(False)
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ShareRelease() ; EAT: the partner's game lets go too
	EndIf
EndFunction

Function VisionEffectNoTimestop(Formlist RefsInvolved, Formlist ActorsToFreeze = None, bool bCustomMusic = False)

	Game.ShowFirstPersonGeometry(False)
	PlayerREF.SetAlpha(0.1)
	PlayerREF.AddPerk(_00E_VisionPerk)
	UpdateSpeed(PlayerREF)
	MagRacialBattlecryFire.Play(PlayerREF)
	
	if !bCustomMusic
		_00E_SilenceAbruptHighPriority.Add()
	EndIf
	
	AudioCategoryFST.Mute()
	PlayerVisionStartMarker = PlayerREF.PlaceAtMe(XMarker as form, 1, false, false)
	PlayerVisionFailsaveMarker.MoveTo(PlayerREF)
	PlayerREF.SetGhost(True)
	VisionSound = _00E_VisionLPM.Play(PlayerREF)
	_00E_VisionStartImod.Apply()
	
	If PlayerREF.IsInInterior()
		_00E_VisionShaderParticles.Apply(0.5)
	EndIf
	
	If EnderalAllTogether.IsLoaded()
		; EAT: all actors change in one frame (no actor-by-actor pop-in), then their effect plays.
		Actor[] kVisionRefs = EnderalAllTogether.ApplyVisionStart(RefsInvolved, ActorsToFreeze)
		Int iVision = 0
		While kVisionRefs && iVision < kVisionRefs.Length
			MS04MemoryFXBody01VFX.Play(kVisionRefs[iVision])
			iVision += 1
		EndWhile
	Else
		if RefsInvolved != None
			Int iIndex = 0
			int nItems = RefsInvolved.GetSize()
			While iIndex < nItems
				Actor VisionREF = RefsInvolved.GetAt(iIndex) as Actor
				if VisionREF
					if VisionREF.IsDisabled()
						VisionREF.EnableNoWait()
					EndIf
					VisionRef.SetAlpha(0.5)
					MS04MemoryFXBody01VFX.Play(VisionREF)
				endif
				iIndex += 1
			EndWhile
		endif

		if ActorsToFreeze != None
			int iIndex02 = ActorsToFreeze.GetSize()

			while iIndex02 > 0
				iIndex02 -= 1
				Actor FreezeREF = ActorsToFreeze.GetAt(iIndex02) as Actor
				FreezeREF.EnableAI(False)
			EndWhile
		endif
	EndIf
	
	_00E_MQ16_VisionIMOD.Remove()
	_00E_VisionImod.ApplyCrossFade(1)
	
EndFunction

Function VisionEffectNoTimestopStop(Formlist RefsInvolved, Formlist ActorsToFreeze = None, bool bHasBeenRestrained = False)

	PlayerREF.SetAlpha(1.0)
	Game.ShowFirstPersonGeometry(True)
	
	If !bHasBeenRestrained
		If PlayerVisionFailsaveMarker.GetDistance(PlayerREF) <= 1000
			PlayerREF.MoveTo(PlayerVisionStartMarker)
		Elseif PlayerVisionFailsaveMarker.GetDistance(PlayerREF) >= 1000
			PlayerREF.MoveTo(PlayerVisionFailsaveMarker)
		EndIf
	EndIf
	
	_00E_VisionEndImod.ApplyCrossFade(1)
	If PlayerREF.IsInInterior()
		_00E_VisionShaderParticles.Remove(0.5)
	EndIf
	
	If EnderalAllTogether.IsLoaded()
		; EAT: all actors change back in one frame.
		Actor[] kVisionRefs = EnderalAllTogether.ApplyVisionEnd(RefsInvolved, ActorsToFreeze)
		Int iVision = 0
		While kVisionRefs && iVision < kVisionRefs.Length
			MS04MemoryFXBody01VFX.Stop(kVisionRefs[iVision])
			iVision += 1
		EndWhile
	Else
		if RefsInvolved != None
			int nItems = RefsInvolved.GetSize()
			Int iIndex = 0
			While iIndex < nItems
				Actor VisionREF = RefsInvolved.GetAt(iIndex) as Actor
				if VisionREF
					MS04MemoryFXBody01VFX.Stop(VisionREF)
					VisionRef.SetAlpha(1)
				endif
				iIndex += 1
			EndWhile
		endif

		if ActorsToFreeze != None
			int iIndex02 = ActorsToFreeze.GetSize()

		    while iIndex02 > 0
		        iIndex02 -= 1
		        Actor FreezeREF = ActorsToFreeze.GetAt(iIndex02) as Actor
		        FreezeREF.EnableAI(True)
		    EndWhile
		endif
	EndIf
	
	AudioCategoryFST.UnMute()
	PlayerREF.SetGhost(False)
	Sound.StopInstance(VisionSound)
	MAGConjurePortalClose.Play(PlayerREF)
	_00E_SilenceAbruptHighPriority.Remove()
	PlayerREF.RemovePerk(_00E_VisionPerk)
	
	If PlayerREF.GetActorValue("speedMult") < 50
		PlayerREF.SetActorValue("speedMult", 100)
	EndIf
	
	UpdateSpeed(PlayerREF)
	_00E_MQ16_VisionIMOD.Remove()
	_00E_VisionImod.Remove()
	If EnderalAllTogether.IsLoaded()
		EnderalAllTogether.ShareRelease() ; EAT: the partner's game lets go too
	EndIf
EndFunction

Function UpdateSpeed(Actor SpeedUpdateActor)

	If SpeedUpdateActor.HasSpell(_00E_Vision_UpdateAb)
		SpeedUpdateActor.RemoveSpell(_00E_Vision_UpdateAb)
	EndIf
	
	SpeedUpdateActor.AddSpell(_00E_Vision_UpdateAb, False)
	Wait(0.1)
	SpeedUpdateActor.RemoveSpell(_00E_Vision_UpdateAb)

EndFunction

float fPlayerSpeedBeforeVision

ObjectReference Property PlayerVisionStartMarker Auto Hidden
ObjectReference Property PlayerVisionFailsaveMarker Auto

int VisionSound

SPELL Property _00E_Vision_TimeSpell  Auto  

SPELL Property _00E_Vision_NoTimeSpell  Auto  

SPELL Property _00E_Vision_NoTimeSubtleSpell  Auto  

ImageSpaceModifier Property _00E_VisionStartTimestopIMOD  Auto  

ImageSpaceModifier Property _00E_VisionIMOD  Auto  

MusicType Property _00E_SilenceAbruptHighPriority  Auto  

Sound Property MagRacialBattlecryFire  Auto  

actor Property PlayerRef  Auto  

Sound Property _00E_VisionLPM  Auto  

ImageSpaceModifier Property _00E_VisionStartImod  Auto  

ShaderParticleGeometry Property _00E_VisionShaderParticles  Auto  

SoundCategory Property AudioCategoryFST  Auto  

VisualEffect Property MS04MemoryFXBody01VFX  Auto  

ImageSpaceModifier Property _00E_MQ16_VisionIMOD  Auto  

Sound Property MAGConjurePortalClose  Auto  

SPELL Property _00E_Vision_UpdateAb  Auto  

Perk Property _00E_VisionPerk  Auto  

STATIC Property XMarker  Auto  

ImageSpaceModifier Property _00E_VisionEndImod  Auto  
  

;=====================================================================================
; EAT: the channeled Second Breath (see make_esp.py and _EAT_ChanneledArcaneFever).
; Every beam hit makes a new, one-frame effect on the target, so neither the fever nor the target's glow can live in
; the effect: whatever a hit adds is added again ~7 times a second (Restoration's glow stacked into a white ball).
; _EAT_ChanneledArcaneFever reports each hit here instead. The healed target gets Restoration's glow and swirl once,
; for as long as the beam keeps hitting it (on every player's game), and the caster's game adds the fever for the time
; the beam keeps hitting, with one message when it stops.
;=====================================================================================

float Property EAT_BEAM_END = 1.0 AutoReadOnly ; seconds without a hit that end a channel
float Property EAT_FEVER_STEP = 0.3 AutoReadOnly ; most fever time one hit counts (two beam relaunches)

float fEATFeverTotal
float fEATFeverLastHit
float fEATFeverRate ; fever per second of the channel running now, worked out by its first hit
bool bEATFeverActive
Actor[] kEATHealTargets ; everyone a beam heals right now on this game (two healers: two targets)
float[] fEATHealLastHit
bool bEATUpdating

Function EATHealHit(Actor akTarget)
	If !akTarget
		return
	EndIf
	If !kEATHealTargets
		kEATHealTargets = new Actor[4]
		fEATHealLastHit = new float[4]
	EndIf
	float fNow = Utility.GetCurrentRealTime()
	int i = kEATHealTargets.Find(akTarget)
	If i < 0
		i = kEATHealTargets.Find(None)
		If i < 0 ; more than four at once: the one healed longest ago makes room
			i = 0
			int j = 1
			While j < kEATHealTargets.Length
				If fEATHealLastHit[j] < fEATHealLastHit[i]
					i = j
				EndIf
				j += 1
			EndWhile
			EATHealFX(i, false)
		EndIf
		kEATHealTargets[i] = akTarget
		fEATHealLastHit[i] = fNow ; first: OnUpdate may run while the effect starts, and must not take the slot for expired
		EATHealFX(i, true)
	EndIf
	fEATHealLastHit[i] = fNow
	EATKeepUpdating()
EndFunction

Function EATHealFX(int aiSlot, bool abPlay)
	Actor kTarget = kEATHealTargets[aiSlot]
	If !kTarget
		return
	EndIf
	If !abPlay
		kEATHealTargets[aiSlot] = None ; before the calls below, which let other beam hits run in between
	EndIf
	EffectShader kGlow = Game.GetFormFromFile(0x00012FD9, "Skyrim.esm") as EffectShader ; Restoration's heal glow
	; Restoration's heal swirl (the art object HealTargetFX), through our visual effect: Papyrus can't play art directly
	VisualEffect kSwirl = Game.GetFormFromFile(0x815, "EnderalAllTogether.esp") as VisualEffect ; _EAT_HealSwirlVFX
	If abPlay
		kGlow.Play(kTarget, -1.0)
		If kSwirl
			kSwirl.Play(kTarget, -1.0)
		EndIf
	ElseIf kEATHealTargets.Find(kTarget) < 0 ; a new hit meanwhile gave it a slot again: its glow stays
		kGlow.Stop(kTarget)
		If kSwirl
			kSwirl.Stop(kTarget)
		EndIf
	EndIf
EndFunction

; True while a channel runs: its later hits pass -1.0 to EATFeverHit and skip working out the rate again (two equipped
; spells, their effects and a perk: about ten game calls per hit, several hits a second).
bool Function EATFeverChannelOn()
	return bEATFeverActive
EndFunction

Function EATFeverHit(float afPerSecond)
	If afPerSecond < 0.0
		afPerSecond = fEATFeverRate
	Else
		fEATFeverRate = afPerSecond
	EndIf
	; Before the first native call: another hit (the other hand) can only run in between from there on, and must see the
	; channel already started instead of starting it a second time.
	bool bFirst = !bEATFeverActive
	If bFirst
		bEATFeverActive = true
		fEATFeverTotal = 0.0
		fEATFeverLastHit = 0.0 ; not the last channel's: OnUpdate would end this one before its first hit is counted
	EndIf
	float fNow = Utility.GetCurrentRealTime()
	float fAmount = afPerSecond * 0.15 ; the first hit counts as one beam relaunch (0.15 s, make_esp.py BEAM_RELAUNCH)
	If !bFirst && fEATFeverLastHit > 0.0
		float fElapsed = fNow - fEATFeverLastHit
		If fElapsed > EAT_FEVER_STEP
			fElapsed = EAT_FEVER_STEP
		ElseIf fElapsed < 0.0
			fElapsed = 0.0
		EndIf
		fAmount = afPerSecond * fElapsed
	EndIf
	fEATFeverLastHit = fNow ; before anything that can pause this function, so OnUpdate never sees a stale hit
	EATKeepUpdating()
	If fAmount > 0.0
		EATAddFever(fAmount)
	EndIf
EndFunction

Function EATKeepUpdating()
	If !bEATUpdating
		bEATUpdating = true
		RegisterForSingleUpdate(0.25)
	EndIf
EndFunction

Event OnUpdate()
	; Cleared first: a hit arriving while this runs registers the next update itself.
	bEATUpdating = false
	float fNow = Utility.GetCurrentRealTime()
	; A hit time later than now comes from before the game was restarted (the real-time clock starts again at 0): a
	; channel saved while it ran is over.
	bool bHealing = false
	int i = 0
	While kEATHealTargets && i < kEATHealTargets.Length
		If kEATHealTargets[i]
			If fNow < fEATHealLastHit[i] || fNow - fEATHealLastHit[i] >= EAT_BEAM_END
				EATHealFX(i, false)
			Else
				bHealing = true
			EndIf
		EndIf
		i += 1
	EndWhile
	If bEATFeverActive && fEATFeverLastHit > 0.0 && (fNow < fEATFeverLastHit || fNow - fEATFeverLastHit >= EAT_BEAM_END)
		bEATFeverActive = false
		If fEATFeverTotal > 0.0
			Message kMsg = Game.GetFormFromFile(0x00036F95, "Skyrim.esm") as Message ; _00E_Player_sArcaneFeverIncreased
			Sound kSound = Game.GetFormFromFile(0x0002F10B, "Enderal - Forgotten Stories.esm") as Sound ; _00E_FS_IncreaseArcaneFeverM
			If kMsg
				kMsg.Show(fEATFeverTotal, -PlayerRef.GetActorValue("LastFlattered"))
			EndIf
			If kSound
				kSound.Play(PlayerRef)
			EndIf
		EndIf
	EndIf
	If bHealing || bEATFeverActive
		EATKeepUpdating()
	EndIf
EndEvent

Function EATAddFever(float afAmount)
	; Arcane fever is stored as negative LastFlattered. It stops at 100 (Overwhelming Arcane Fever, _00E_EPUpdateFunctions).
	float fRoom = 100.0 + PlayerRef.GetActorValue("LastFlattered")
	If afAmount > fRoom
		afAmount = fRoom
	EndIf
	If afAmount <= 0.0
		return
	EndIf
	PlayerRef.ModActorValue("LastFlattered", -afAmount)
	fEATFeverTotal += afAmount
EndFunction
