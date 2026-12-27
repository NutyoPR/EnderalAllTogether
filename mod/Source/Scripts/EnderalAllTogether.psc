Scriptname EnderalAllTogether Hidden
{Enderal AllTogether: shares small bits of world state with your Skyrim Together party (see EnderalAllTogether.dll).
Without the plugin the native functions are unbound: IsLoaded() then returns False and scripts leave things alone.}

; True when the Enderal AllTogether plugin is installed.
Bool Function IsLoaded() global native

; Stores a value under a key and shares it with the party. Keys must not contain | = ; @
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

; True while your own Eye of the Storm runs.
Bool Function IsSlowingParty() global native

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

; A line in the plugin's log (EnderalAllTogether.log), for co-op steps that can go wrong. LogNpc adds the NPC's form ID and
; name. Only behind IsLoaded(), or in functions the plugin runs.
Function LogLine(String asLine) global native
Function LogNpc(Actor akActor, String asLine) global native


; ---- helpers for patched scripts: safe without the plugin ----

; True on the one game that does what only one may (spawn, share a death, run a fight): the leader's in co-op, always
; alone or without the plugin.
Bool Function RunsHere() global
	Return !IsLoaded() || IsDesignatedPlayer()
EndFunction

; Another player's character as this game shows it.
Bool Function IsPartner(Actor akActor) global
	Return IsLoaded() && InCoop() && IsOtherPlayer(akActor)
EndFunction

; akActor died here: every game kills its copy (ApplySharedDeath).
Function ShareDeath(Actor akActor) global
	If akActor && IsLoaded() && InCoop()
		ShareValue("npcdead:" + akActor.GetFormID(), 1)
	EndIf
EndFunction

; Returns once the book menu is closed: unpaused menus run OnRead while you're still reading.
Function WaitForBookClosed() global
	While UI.IsMenuOpen("Book Menu")
		Utility.WaitMenuMode(0.2)
	EndWhile
EndFunction

; The form whose ID follows the prefix of a shared key ("npcdead:1234" gives form 1234).
Form Function KeyForm(String asKey) global
	Return Game.GetFormEx(StringUtil.Substring(asKey, StringUtil.Find(asKey, ":") + 1) as Int)
EndFunction

; MQ06's High One vision (phase 10's end of MQ06_SC1_PlayerEncountersHighOne): that phase waits for Tealor, whom only the
; leader's game moves, so a member's own copy reached it too late. Stage 15 ends the vision; one started after it stays.
Function MQ06StartVision(_00E_MQ06_Functions akMQ06) global
	If !akMQ06 || akMQ06.GetStageDone(15)
		LogLine("MQ06Vision skipped: stage 15 is done")
		Return
	EndIf
	; A member elsewhere when the leader's vision starts keeps their own screen.
	Actor kJespar = akMQ06._00E_MC_JesparREF
	If kJespar && Game.GetPlayer().GetParentCell() != kJespar.GetParentCell()
		LogLine("MQ06Vision skipped: this player isn't in Jespar's cell")
		Return
	EndIf
	If !ClaimSceneStep("MQ06Vision")
		Return
	EndIf
	akMQ06.TurnActorsTranslucent()
	; Stage 15 came during the vision's 2 s intro: EndVision removed the vision before it was up, or is about to. What
	; was just started has nothing left to end it.
	If akMQ06.GetStageDone(15)
		akMQ06._00E_MQ06_HighOneVisionLoop.Remove()
	EndIf
EndFunction


; ---- run by the plugin ----

; A cutscene step the leader's game shared (ShareSceneStep).
Function OnPartySceneStep(String asStep) global
	If asStep == "MQ06Vision"
		MQ06StartVision(Game.GetFormFromFile(0x0002EBA4, "Skyrim.esm") as _00E_MQ06_Functions)
	ElseIf StringUtil.Find(asStep, "DustPit") == 0
		_00E_NQR01_Functions kDustPit = Game.GetFormFromFile(0x0013EB12, "Skyrim.esm") as _00E_NQR01_Functions
		If kDustPit
			kDustPit.EATPartyStep(asStep)
		EndIf
	ElseIf asStep == "RagaKneels"
		_00E_FS_NQR01_Battle04_TransformSC kRaga = Game.GetFormFromFile(0x00043C13, "Skyrim.esm") as _00E_FS_NQR01_Battle04_TransformSC
		If kRaga
			kRaga.EATTransformEffects()
		EndIf
	Else
		LogLine("scene step " + asStep + ": no script here runs it")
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

; A shared value arrived from the party: forwarded to scripts that can't listen for mod events.
Function OnShared(String asKey, Int aiValue) global
	ApplyShared(asKey, aiValue, False)
EndFunction

; The leader's state, on joining or loading in a party: like OnShared, but what the party collected before only
; disappears here, without rewards.
Function OnSharedJoin(String asKey, Int aiValue) global
	ApplyShared(asKey, aiValue, True)
EndFunction

Function ApplyShared(String asKey, Int aiValue, Bool abJoin) global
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
		ApplyBounty(KeyForm(asKey) as Quest, aiValue)
	ElseIf StringUtil.Find(asKey, "nq22page:") == 0 && aiValue == 1
		_00E_NQ22_PageSC kPage = KeyForm(asKey) as _00E_NQ22_PageSC
		If kPage
			kPage.TakenByParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "mq04stone:") == 0 && aiValue == 1
		_00E_MQ04_Firescript kStone = KeyForm(asKey) as _00E_MQ04_Firescript
		If kStone
			kStone.SavedByParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "mq04destroyed:") == 0 && aiValue == 1
		_00E_MQ04_Firescript kStone = KeyForm(asKey) as _00E_MQ04_Firescript
		If kStone
			kStone.DestroyedByParty()
		EndIf
	ElseIf asKey == "count:icecaps" ; a party member ate an icecap
		ApplyIcecaps()
	ElseIf StringUtil.Find(asKey, "skullsphere:") == 0 && aiValue == 1 ; a party member used NQ03's master skull
		_00E_NQ03_SkullSphereSC kSphere = KeyForm(asKey) as _00E_NQ03_SkullSphereSC
		If kSphere ; only while it's in memory here; otherwise its OnLoad removes it later
			kSphere.EATTakenByParty(True)
		EndIf
		If !abJoin
			_00E_NQ03_SkullSphereSC.RewardFromParty()
		EndIf
	ElseIf StringUtil.Find(asKey, "npcrace:") == 0 ; an NPC changed race on a party member's game (a boss's second phase)
		ApplySharedRace(KeyForm(asKey) as Actor)
	ElseIf StringUtil.Find(asKey, "npcdead:") == 0 && aiValue == 1 ; an NPC died on a party member's game (a boss's second phase)
		ApplySharedDeath(KeyForm(asKey) as Actor)
	ElseIf StringUtil.Find(asKey, "magsym:") == 0 && aiValue >= 0 ; a party member took a magical symbol (value: count * 100000 + its EP)
		_00E_EPOnMagicalSymbolDis kSymbol = KeyForm(asKey) as _00E_EPOnMagicalSymbolDis
		If kSymbol ; only while it's in memory here; otherwise its OnLoad removes it later
			kSymbol.TakenByParty()
		EndIf
		If !abJoin
			_00E_EPOnMagicalSymbolDis.RewardFromParty(aiValue % 100000, aiValue / 100000)
		EndIf
	ElseIf StringUtil.Find(asKey, "mystsym:") == 0 && aiValue >= 0 ; a party member took a mystical symbol (value: count * 100000 + its EP)
		_00E_FS_MysticalSymbolSC kMystical = KeyForm(asKey) as _00E_FS_MysticalSymbolSC
		If kMystical
			kMystical.TakenByParty()
		EndIf
		If !abJoin
			_00E_FS_MysticalSymbolSC.RewardFromParty(aiValue % 100000, aiValue / 100000)
		EndIf
	EndIf
EndFunction

; A symbol a party member took: the message, sound, EP and achievement upstream gives for taking it yourself. aiCount:
; the party's count with this symbol (0: the synced count here). The achievement comes at aiAchievementAt.
Function RewardSymbol(GlobalVariable akCollected, Message akMessage, Int aiTotal, Int aiRewardExp, Int aiCount, String asAchievement, Int aiAchievementAt) global
	If !akCollected
		Return
	EndIf
	Int iCount = aiCount
	If iCount <= 0
		iCount = akCollected.GetValueInt()
	EndIf
	If akMessage
		akMessage.Show(iCount, aiTotal)
	EndIf
	Sound kSound = Game.GetFormFromFile(0x0003CAE6, "Skyrim.esm") as Sound ; _00E_MagicalSymbolSound
	If kSound
		kSound.Play(Game.GetPlayer())
	EndIf
	_00E_EPHandler.GiveEp(aiRewardExp + iCount * 2)
	If iCount == aiAchievementAt
		Steam.UnlockAchievement(asAchievement)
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
; 0 = the fight starts over: back to its own race.
Function ApplySharedRace(Actor akActor, Bool abCheckLoaded = True) global
	If !IsLoaded() || !akActor
		Return
	EndIf
	Int iRace = GetSharedValue("npcrace:" + akActor.GetFormID(), -1) ; -1: never shared
	If akActor.IsDead() || (abCheckLoaded && !akActor.Is3DLoaded())
		If iRace > 0
			LogNpc(akActor, "shared race not applied now: dead " + akActor.IsDead() + ", loaded " + akActor.Is3DLoaded())
		EndIf
		Return
	EndIf
	Race kRace = Game.GetFormEx(iRace) as Race
	If iRace == 0
		kRace = akActor.GetActorBase().GetRace()
	EndIf
	If iRace != -1 && kRace && akActor.GetRace() != kRace
		LogNpc(akActor, "changing to the shared race")
		akActor.SetRace(kRace)
	ElseIf iRace > 0
		LogNpc(akActor, "shared race: nothing to do, race found " + (kRace != None))
	EndIf
EndFunction

; Skyrim Together only passes on an NPC's death from the game that runs its AI, so when a partner's copy dies first, it
; lies dead there while it keeps fighting everywhere else. Scripts share such a death as "npcdead:<actor form ID>" = 1
; and every game kills its copy too (even if essential). Like ApplySharedRace, an actor that isn't loaded is left to its
; OnLoad. A shared race it doesn't have yet comes first, so it doesn't die in its old form: the NPC's
; OnRaceSwitchComplete then calls this again (as Arveldhiin's does).
Function ApplySharedDeath(Actor akActor, Bool abCheckLoaded = True) global
	If !IsLoaded() || !akActor || GetSharedValue("npcdead:" + akActor.GetFormID(), 0) != 1
		Return
	EndIf
	If akActor.IsDead() || (abCheckLoaded && !akActor.Is3DLoaded())
		LogNpc(akActor, "shared death not applied now: dead " + akActor.IsDead() + ", loaded " + akActor.Is3DLoaded())
		Return
	EndIf
	Race kRace = Game.GetFormEx(GetSharedValue("npcrace:" + akActor.GetFormID(), 0)) as Race
	If kRace && akActor.GetRace() != kRace
		LogNpc(akActor, "shared death waits for the shared race")
		akActor.SetRace(kRace)
		Return
	EndIf
	; KillEssential only ends it for unique NPCs, which most bosses aren't
	akActor.GetActorBase().SetEssential(False)
	akActor.Kill()
	LogNpc(akActor, "killed for the shared death, dead now: " + akActor.IsDead())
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

; The unstuck key, while guards fight you over a bounty they won't let you pay: in co-op it's cleared for free (such
; bounties are mostly the mod's fault). Not through PlayerPayCrimeGold, which can send you to jail; you keep stolen items.
Function PayBounty(Int aiFactionID) global
	Faction kFaction = Game.GetFormEx(aiFactionID) as Faction
	If !kFaction
		Return
	EndIf
	Int iBounty = kFaction.GetCrimeGold()
	If iBounty <= 0
		Return
	EndIf
	If !InCoop() ; without Skyrim Together the bounty is your own: paid, as surrendering would, if you can afford it
		Actor kPlayer = Game.GetPlayer()
		If kPlayer.GetGoldAmount() < iBounty
			Debug.Notification("Enderal AllTogether: not enough gold for a bounty of " + iBounty)
			Return
		EndIf
		kPlayer.RemoveItem(Game.GetFormEx(0x0000000F), iBounty, True) ; silent: our own message says it
	EndIf
	kFaction.SetCrimeGold(0)
	kFaction.SetCrimeGoldViolent(0)
	Game.GetPlayer().StopCombatAlarm()
	Debug.Notification("Enderal AllTogether: bounty of " + iBounty + " cleared")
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
