Scriptname EnderalAllTogether Hidden
{Enderal AllTogether: shares small bits of world state with your Skyrim Together party (see EnderalAllTogether.dll).
Without the plugin the native functions are unbound: IsLoaded() then returns False and scripts leave things alone.}

; True when the Enderal AllTogether plugin is installed.
Bool Function IsLoaded() global native

; Stores a value under a key and shares it with the party. Keys must not contain | = ;
Function ShareValue(String asKey, Int aiValue) global native

; The value stored under a key (yours or a party member's), or aiDefault if there is none.
; When a value arrives from the party, the mod event "EnderalAllTogether_Shared" is sent (strArg = key, numArg = value).
Int Function GetSharedValue(String asKey, Int aiDefault) global native

; Party counters, keys starting with "count:": adds aiDelta here and on every game, as a difference, so two players
; counting at the same moment both count. Returns the new value. Arrivals are announced like shared values (OnShared).
Int Function AddSharedCount(String asKey, Int aiDelta) global native

; How much of the party counter asCount this game hasn't applied yet (asApplied: kept in this save, never shared),
; marked as applied in the same step: two scripts asking at once never both get it.
Int Function ClaimCountDelta(String asCount, String asApplied) global native

; True when running under Skyrim Together (the plugin found its API), so other players may be around.
Bool Function InCoop() global native

; True on exactly one machine in the party: the Skyrim Together party leader's, and always when playing alone or without
; the plugin installed. Scenes use it so only one game moves NPCs around.
Bool Function IsDesignatedPlayer() global native

; A scene let go of the player here (fade gone, controls back, vision over): the party's games do the same.
Function ShareRelease() global native

; The player is about to travel (Myrad, Ark's signposts, story teleports): the party's games follow to the same
; destination. Call it right before the player's own MoveTo, so every game loads the destination at the same time (the
; plugin moves the others itself, as soon as they're out of menus and furniture).
Function ShareTravel(ObjectReference akDestination) global native

; The Myrad flight ended on the leader's game: the others put their copy of the leader back into normal animation
; (it kept playing the flight and slid away).
Function ShareMountReset() global native

; Eye of the Storm started (abStart, for afSeconds) or ended on this player's game: it slows every game at once.
Function ShareSlowTime(Bool abStart, Float afSeconds) global native

; True while a party member's Eye of the Storm slows this game (your own talent's end leaves the slowdown on then).
Bool Function IsSlowedByParty() global native

; True for another player's character as this game shows it (talents never mark or target your partner).
Bool Function IsOtherPlayer(Actor akActor) global native

; Eldritch Blood turned akVictim against akTarget (None: against whoever it fights) on this game: the others do too.
Function ShareFrenzy(Actor akVictim, Actor akTarget, Float afDamageMult, Int aiSeconds) global native

; A vision without time stop starts (ApplyVisionStart) or ends (ApplyVisionEnd): every change to the involved actors
; (enabled, half transparent / opaque again) and to the frozen ones (AI off / on) happens in one frame on the main thread.
; Latent: returns once it happened, with the involved actors that exist (for their visual effect).
Actor[] Function ApplyVisionStart(FormList akRefs, FormList akFreeze) global native
Actor[] Function ApplyVisionEnd(FormList akRefs, FormList akFreeze) global native

; A step of a cutscene that only the leader's game reaches in time (the others' copies of the scene wait for an NPC the
; leader's game moves): the leader's game shares it and the others run it from OnPartySceneStep. Does nothing elsewhere.
Function ShareSceneStep(String asStep) global native

; True the first time asStep is claimed on this game since it loaded, so the leader's step and this game's own copy of
; the scene don't both run it.
Bool Function ClaimSceneStep(String asStep) global native

; MQ06's High One vision (scene MQ06_SC1_PlayerEncountersHighOne, phase 10's end). That phase waits for Tealor to talk
; to the player; on a member's game the leader's game moves him, so it only ended after the leader's conversation, when
; the vision was already over (the 2026-12-19 test: no vision for the member at all). Stage 15 ends the vision; a vision
; started after it would stay on for good.
Function MQ06StartVision(_00E_MQ06_Functions akMQ06) global
	If !akMQ06 || akMQ06.GetStageDone(15)
		Return
	EndIf
	; A member elsewhere when the leader's vision starts keeps their own screen.
	Actor kJespar = akMQ06._00E_MC_JesparREF
	If kJespar && Game.GetPlayer().GetParentCell() != kJespar.GetParentCell()
		Return
	EndIf
	If !ClaimSceneStep("MQ06Vision")
		Return
	EndIf
	akMQ06.TurnActorsTranslucent()
	; Stage 15 came during the vision's 2 s intro and EndVision already moved on (it sets stage 20 after removing the
	; vision): what was just started has nothing left to end it.
	If akMQ06.GetStageDone(20)
		akMQ06._00E_MQ06_HighOneVisionLoop.Remove()
	EndIf
EndFunction


; ---- run by the plugin ----

; A cutscene step the leader's game shared (ShareSceneStep).
; MQ05's ritual and MQ06's vision take the player's gear (GearHold.cpp). Each game keeps its own player's in a chest
; no one reaches, _EAT_GearHoldREF, instead of the vanilla chest Skyrim Together syncs (whoever reached that first kept
; their gear, the others lost theirs), and hands it back after Calia.
Function HoldGear(ObjectReference akFrom, ObjectReference akHold = None) global
	If !akHold
		akHold = Game.GetFormFromFile(0x00000820, "EnderalAllTogether.esp") as ObjectReference
	EndIf
	If akFrom && akHold
		akFrom.RemoveAllItems(akHold, False, True)
	EndIf
EndFunction

Function ReturnHeldGear(ObjectReference akHold) global
	If akHold && akHold.GetNumItems() > 0
		akHold.RemoveAllItems(Game.GetPlayer(), False, True)
		Debug.Notification("Your belongings were returned to you.")
	EndIf
EndFunction

Function OnPartySceneStep(String asStep) global
	If asStep == "MQ06Vision"
		MQ06StartVision(Game.GetFormFromFile(0x0002EBA4, "Skyrim.esm") as _00E_MQ06_Functions)
	EndIf
EndFunction

; Undoes what scenes do to the player: vision effects, a black-hold fade, disabled controls. Runs on the partner's game
; when a scene releases the player elsewhere. While this player is meditating (the class menu) or riding (a horse, or
; Myrad's flight, which is a mount too) the controls are theirs: only the scene's leftovers go.
Function Release() global
	Actor kPlayer = Game.GetPlayer()
	Location kClassMenu = Game.GetFormFromFile(0x0005BD1F, "Skyrim.esm") as Location ; _00E_ClassMenuLocation
	ReleaseHere(!kPlayer.IsOnMount() && !(kClassMenu && kPlayer.IsInLocation(kClassMenu)))
EndFunction

Function ReleaseHere(Bool abControls) global
	Actor kPlayer = Game.GetPlayer()
	_00E_VisionControl kVision = _00E_PlayerFunctions.GetVisionControl()
	If kVision
		If kPlayer.HasPerk(kVision._00E_VisionPerk)
			kVision.VisionEffectNoTimestopStop(None, None, True)
		EndIf
		If kPlayer.HasSpell(kVision._00E_Vision_TimeSpell)
			kVision.VisionEffectTimestopStop(True)
		EndIf
	EndIf
	_00E_FadeToBlackControl kFade = _00E_PlayerFunctions.GetFadeToBlackControl()
	If kFade
		kFade.FadeToBlackHoldImod.Remove()
		kFade.FadeToBlackIMOD.Remove() ; a fade caught halfway
	EndIf
	ImageSpaceModifier.RemoveCrossFade(0.0)
	; Leftovers of a scene that broke half-way: the vision's slowdown, transparency and ghost mode.
	If kPlayer.GetActorValue("SpeedMult") < 50
		kPlayer.SetActorValue("SpeedMult", 100)
		If kVision
			kVision.UpdateSpeed(kPlayer) ; apply it now, not at the next sprint or weapon draw
		EndIf
	EndIf
	If !IsSlowedByParty() ; a partner's Eye of the Storm whose end never arrived, not one that still runs
		SlowTimeWithParty(False)
	EndIf
	kPlayer.SetAlpha(1.0)
	kPlayer.SetGhost(False)
	If !abControls
		Return
	EndIf
	Game.EnablePlayerControls()
	Game.SetPlayerAIDriven(False)
	Game.SetHUDCartMode(False)
	Game.ShowFirstPersonGeometry(True)
EndFunction

; This player is back up after going down (a Skyrim Together respawn, or a bleedout that ended; called by the plugin):
; effects the respawn cleared come back.
Function Respawned() global
	Actor kActor = Game.GetPlayer()
	_00E_EPUpdateFunctions kPlayer = kActor as _00E_EPUpdateFunctions
	If !kPlayer
		Return
	EndIf
	; The Overwhelming Arcane Fever screen (and its ability, should the respawn have taken it): the fever itself counts,
	; not only the ability, so both come back at once instead of at the fever's next update.
	Spell kFever = Game.GetFormFromFile(0x809, "EnderalAllTogether.esp") as Spell ; _EAT_Arkanistenfieber100
	If kFever && !kActor.HasSpell(kFever) && -kActor.GetActorValue("LastFlattered") >= 100.0
		kActor.AddSpell(kFever, False) ; quietly: the "fever overwhelms you" message was shown when it first did
	EndIf
	kPlayer.EATFeverOverwhelmed(false, true) ; puts the screen back while the ability is there
EndFunction

; A party member's Eye of the Storm: time slows on this game too, for as long as it does on theirs (called by the plugin).
; Same ability as the talent's (slowdown, its screen effect, no kill moves), without the talent itself.
Function SlowTimeWithParty(Bool abStart) global
	Spell kAb = Game.GetFormFromFile(0x0003A477, "Skyrim.esm") as Spell ; _00E_A2_EyeOfTheStormAb
	MagicEffect kOwnCast = Game.GetFormFromFile(0x0003A46E, "Skyrim.esm") as MagicEffect ; _00E_A2_EyeOfTheStormME
	Actor kPlayer = Game.GetPlayer()
	If !kAb
		Return
	EndIf
	If abStart
		If !kPlayer.HasSpell(kAb)
			kPlayer.AddSpell(kAb, False)
		EndIf
	ElseIf kPlayer.HasSpell(kAb) && !(kOwnCast && kPlayer.HasMagicEffect(kOwnCast)) ; your own Eye of the Storm keeps going
		kPlayer.RemoveSpell(kAb)
	EndIf
EndFunction

; A party member's Eldritch Blood (called by the plugin): the same frenzy on the same enemy, so the game that controls
; its AI turns it. Its explosion stays on the caster's game (_00E_A2_EldritchBloodSC).
Function FrenzyFromPartner(Actor akVictim, Actor akTarget, Float afDamageMult, Int aiSeconds) global
	Spell kFrenzy = Game.GetFormFromFile(0x000EEF9D, "Skyrim.esm") as Spell ; _00E_A2_EldritchBloodVictimSP
	If !kFrenzy || !akVictim || akVictim.IsDead()
		Return
	EndIf
	kFrenzy.SetNthEffectMagnitude(0, afDamageMult)
	kFrenzy.SetNthEffectDuration(0, aiSeconds)
	kFrenzy.Cast(akVictim, akVictim)
	If akTarget && !akTarget.IsDead()
		Utility.Wait(0.2)
		akVictim.StartCombat(akTarget)
	EndIf
EndFunction

; A shared value arrived from the party. Scripts that can't listen for mod events, such as
; quest scripts, get their updates here.
Function OnShared(String asKey, Int aiValue) global
	If StringUtil.Find(asKey, "bench:") == 0 ; EATBench (testing, see tools/BENCH.md): the partner asks this game to answer its tests
		If asKey == "bench:listen" && aiValue > 0
			EATBench.Answer(aiValue)
		EndIf
		Return
	EndIf
	If StringUtil.Find(asKey, "tg:") == 0 ; a party member's tavern game (_SAG_PlayCards_MainScript)
		_SAG_PlayCards_MainScript kWatch = Game.GetFormFromFile(0x001462FF, "Skyrim.esm") as _SAG_PlayCards_MainScript
		If kWatch
			kWatch.EATOnShared(asKey, aiValue)
		EndIf
	ElseIf StringUtil.Find(asKey, "bounty:") == 0
		ApplyBounty(Game.GetFormEx(StringUtil.Substring(asKey, 7) as Int) as Quest, aiValue)
	ElseIf StringUtil.Find(asKey, "nq22page:") == 0 && aiValue == 1
		_00E_NQ22_PageSC kPage = Game.GetFormEx(StringUtil.Substring(asKey, 9) as Int) as _00E_NQ22_PageSC
		If kPage
			kPage.TakenByParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "mq04stone:") == 0 && aiValue == 1
		_00E_MQ04_Firescript kStone = Game.GetFormEx(StringUtil.Substring(asKey, 10) as Int) as _00E_MQ04_Firescript
		If kStone
			kStone.SavedByParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "mq04destroyed:") == 0 && aiValue == 1
		_00E_MQ04_Firescript kStone = Game.GetFormEx(StringUtil.Substring(asKey, 14) as Int) as _00E_MQ04_Firescript
		If kStone
			kStone.DestroyedByParty()
		EndIf
	ElseIf asKey == "count:icecaps" ; a party member ate an icecap
		ApplyIcecaps()
	ElseIf StringUtil.Find(asKey, "skullsphere:") == 0 && aiValue == 1 ; a party member used NQ03's master skull
		_00E_NQ03_SkullSphereSC kSphere = Game.GetFormEx(StringUtil.Substring(asKey, 12) as Int) as _00E_NQ03_SkullSphereSC
		If kSphere
			kSphere.TakenByParty()
		Else ; not in memory here: the reward anyway, its OnLoad removes the sphere later
			_00E_NQ03_SkullSphereSC.RewardFromParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "npcrace:") == 0 ; an NPC changed race on a party member's game (a boss's second phase)
		ApplySharedRace(Game.GetFormEx(StringUtil.Substring(asKey, 8) as Int) as Actor)
	ElseIf StringUtil.Find(asKey, "npcdead:") == 0 && aiValue == 1 ; an NPC died on a party member's game (a boss's second phase)
		ApplySharedDeath(Game.GetFormEx(StringUtil.Substring(asKey, 8) as Int) as Actor)
	ElseIf StringUtil.Find(asKey, "magsym:") == 0 && aiValue >= 0 ; a party member took a magical symbol (value: count * 100000 + its EP)
		_00E_EPOnMagicalSymbolDis kSymbol = Game.GetFormEx(StringUtil.Substring(asKey, 7) as Int) as _00E_EPOnMagicalSymbolDis
		If kSymbol ; only while it's in memory here; otherwise its OnLoad removes it later
			kSymbol.TakenByParty()
		EndIf
		_00E_EPOnMagicalSymbolDis.RewardFromParty(aiValue % 100000, aiValue / 100000)
	ElseIf StringUtil.Find(asKey, "mystsym:") == 0 && aiValue >= 0 ; a party member took a mystical symbol (value: count * 100000 + its EP)
		_00E_FS_MysticalSymbolSC kMystical = Game.GetFormEx(StringUtil.Substring(asKey, 8) as Int) as _00E_FS_MysticalSymbolSC
		If kMystical
			kMystical.TakenByParty()
		EndIf
		_00E_FS_MysticalSymbolSC.RewardFromParty(aiValue % 100000, aiValue / 100000)
	EndIf
EndFunction

; The leader's state, arriving when this game joins the party or loads a save in it (the plugin calls this instead of
; OnShared for it): the same, except that what the party collected before only disappears here. No catch-up rewards:
; in co-op everyone plays it together.
Function OnSharedJoin(String asKey, Int aiValue) global
	If StringUtil.Find(asKey, "skullsphere:") == 0
		_00E_NQ03_SkullSphereSC kSphere = Game.GetFormEx(StringUtil.Substring(asKey, 12) as Int) as _00E_NQ03_SkullSphereSC
		If kSphere && aiValue == 1
			kSphere.EATTakenByParty(True) ; otherwise its OnLoad removes it later
		EndIf
	ElseIf StringUtil.Find(asKey, "magsym:") == 0
		_00E_EPOnMagicalSymbolDis kSymbol = Game.GetFormEx(StringUtil.Substring(asKey, 7) as Int) as _00E_EPOnMagicalSymbolDis
		If kSymbol && aiValue >= 0
			kSymbol.TakenByParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "mystsym:") == 0
		_00E_FS_MysticalSymbolSC kMystical = Game.GetFormEx(StringUtil.Substring(asKey, 8) as Int) as _00E_FS_MysticalSymbolSC
		If kMystical && aiValue >= 0
			kMystical.TakenByParty()
		EndIf
	Else
		OnShared(asKey, aiValue)
	EndIf
EndFunction

; Icecaps eaten by the party ("count:icecaps"): each one is +1 carry weight for every player, once. Applies what this
; game hasn't applied yet (_00E_EisprankePotionSCN after eating one, OnShared when a partner did).
Function ApplyIcecaps() global
	Int iDelta = ClaimCountDelta("count:icecaps", "icecaps:applied")
	If iDelta <= 0
		Return
	EndIf
	Actor kPlayer = Game.GetPlayer()
	kPlayer.ModActorValue("CarryWeight", iDelta)
	Message kMsg = Game.GetFormFromFile(0x000493CD, "Skyrim.esm") as Message ; _00E_CarryWeightEispranke
	If kMsg
		kMsg.Show(kPlayer.GetActorValue("CarryWeight"))
	EndIf
EndFunction

; Skyrim Together doesn't sync an NPC's race, so a script that changes it (Arveldhiin's werewolf form) shares it under
; "npcrace:<actor form ID>" = <race form ID>, and every game puts its copy into that race. An actor that isn't loaded is
; left to its OnLoad, which calls this with abCheckLoaded False (Is3DLoaded can still be False there).
Function ApplySharedRace(Actor akActor, Bool abCheckLoaded = True) global
	If !akActor || akActor.IsDead() || (abCheckLoaded && !akActor.Is3DLoaded())
		Return
	EndIf
	Race kRace = Game.GetFormEx(GetSharedValue("npcrace:" + akActor.GetFormID(), 0)) as Race
	If kRace && akActor.GetRace() != kRace
		akActor.SetRace(kRace)
	EndIf
EndFunction

; Skyrim Together only passes on an NPC's death from the game that runs its AI, so when a partner's copy dies first, it
; lies dead there while it keeps fighting everywhere else. Scripts share such a death as "npcdead:<actor form ID>" = 1
; and every game kills its copy too (even if essential). Like ApplySharedRace, an actor that isn't loaded is left to its
; OnLoad. A shared race it doesn't have yet comes first, so it doesn't die in its old form: the NPC's
; OnRaceSwitchComplete then calls this again (as Arveldhiin's does).
Function ApplySharedDeath(Actor akActor, Bool abCheckLoaded = True) global
	If !akActor || akActor.IsDead() || (abCheckLoaded && !akActor.Is3DLoaded()) || GetSharedValue("npcdead:" + akActor.GetFormID(), 0) != 1
		Return
	EndIf
	Race kRace = Game.GetFormEx(GetSharedValue("npcrace:" + akActor.GetFormID(), 0)) as Race
	If kRace && akActor.GetRace() != kRace
		akActor.SetRace(kRace)
		Return
	EndIf
	akActor.KillEssential()
EndFunction

; A bounty board quest moved on in someone else's game: show the same objectives here (the stage itself is shared by
; Skyrim Together). 10 = accepted, 15 = target dead, 20 = paid, then +20 for each further bounty.
Function ApplyBounty(Quest akQuest, Int aiStage) global
	If !akQuest || aiStage <= 0
		Return
	EndIf
	_00E_NQ_Bounty01_Functions kBounty = akQuest as _00E_NQ_Bounty01_Functions
	Int iStep = aiStage % 20
	If iStep == 10
		If aiStage == 10
			akQuest.SetObjectiveCompleted(0)
		EndIf
		akQuest.SetObjectiveDisplayed(aiStage)
		If kBounty
			kBounty._00E_NQ_Bounty01_Status = 1
		EndIf
	ElseIf iStep == 15
		akQuest.SetObjectiveCompleted(aiStage - 5)
		akQuest.SetObjectiveDisplayed(aiStage)
		If kBounty
			kBounty._00E_NQ_Bounty01_Status = 2
		EndIf
	ElseIf iStep == 0
		akQuest.SetObjectiveDisplayed(aiStage - 10, False)
		akQuest.SetObjectiveCompleted(aiStage - 5)
		If kBounty && kBounty._00E_NQ_Bounty01_Status != 10
			; the board's last bounty was paid: it's done for everyone, as on the payer's board
			If aiStage / 20 >= kBounty._00E_NQ_Bounty01_Quest01_mb_FormList.GetSize()
				kBounty._00E_NQ_Bounty01_Status = 10
				akQuest.Stop()
			Else
				kBounty._00E_NQ_Bounty01_Status = 0
			EndIf
		EndIf
	EndIf
EndFunction

; A party member's game showed, completed or failed a quest objective: do the same here (the plugin only sends changes
; that move an objective forward). States: 1 shown, 2/3 completed, 4/5 failed.
Function ApplyObjective(Quest akQuest, Int aiIndex, Int aiState) global
	If !akQuest
		Return
	EndIf
	If aiState == 1
		akQuest.SetObjectiveDisplayed(aiIndex, True)
	Else
		; 3 and 5 are finished AND shown: show it first, or completing a never-shown objective leaves it hidden
		If aiState == 3 || aiState == 5
			akQuest.SetObjectiveDisplayed(aiIndex, True)
		EndIf
		If aiState == 2 || aiState == 3
			akQuest.SetObjectiveCompleted(aiIndex, True)
		ElseIf aiState == 4 || aiState == 5
			akQuest.SetObjectiveFailed(aiIndex, True)
		EndIf
	EndIf
EndFunction

; The unstuck key, while guards fight you over a bounty they won't let you pay: pay it as surrendering would. Paid
; directly (gold removed, bounty cleared) rather than through PlayerPayCrimeGold, which can move you to the faction's
; jail; stolen items stay with you. Only if you can afford it, and only then do the guards stand down.
Function PayBounty(Int aiFactionID) global
	Faction kFaction = Game.GetFormEx(aiFactionID) as Faction
	Actor kPlayer = Game.GetPlayer()
	If !kFaction
		Return
	EndIf
	Int iBounty = kFaction.GetCrimeGold()
	If iBounty <= 0
		Return
	EndIf
	If kPlayer.GetGoldAmount() >= iBounty
		kPlayer.RemoveItem(Game.GetFormEx(0x0000000F), iBounty, True) ; silent: our own message says it
		kFaction.SetCrimeGold(0)
		kFaction.SetCrimeGoldViolent(0)
		kPlayer.StopCombatAlarm()
		Debug.Notification("Enderal AllTogether: bounty of " + iBounty + " paid")
	Else
		Debug.Notification("Enderal AllTogether: not enough gold for a bounty of " + iBounty)
	EndIf
EndFunction

; The unstuck key also ends music that a broken sequence left running; the plugin calls this for each music type the
; game has queued, and the game then picks the right music for where you are again.
Function RemoveMusic(Int aiFormID) global
	MusicType kMusic = Game.GetFormEx(aiFormID) as MusicType
	If kMusic
		kMusic.Remove()
	EndIf
EndFunction

; The unstuck key: the same release, with a notification.
Function Unstuck() global
	ReleaseHere(True)
	SlowTimeWithParty(False) ; asked for: even a partner's slowdown that still runs
	; A fade the engine holds (Skyrim Together's death fade when a bleedout ended without its respawn) isn't an image
	; space modifier: only fading the game back in lifts it. Only here, not on a partner's release: fading in a game
	; that isn't faded flashes black.
	Game.FadeOutGame(False, True, 0.0, 0.5)
	; The plugin stopped every screen effect a broken sequence left on (MQ05's red knockout, MQ06's High One vision): the
	; Overwhelming Arcane Fever screen is driven from a script, so it comes back here while the fever lasts.
	_00E_EPUpdateFunctions kFever = Game.GetPlayer() as _00E_EPUpdateFunctions
	If kFever
		kFever.EATFeverOverwhelmed(False, True)
	EndIf
	Debug.Notification("Enderal AllTogether: unstuck")
EndFunction
