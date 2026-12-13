Scriptname EATBench Hidden
{Enderal AllTogether benchmark: one key (F8 by default, EnderalAllTogether.ini [Debug] iBenchRunKey) runs every test in
 order on this game and shows a message box when it's done. The partner's game answers the network tests by itself:
 it starts listening when this game asks (EnderalAllTogether.OnShared, "bench:listen"), no key needed there.
 Results: Documents/My Games/<game>/Logs/Script/User/EATBench.0.log. See tools/BENCH.md.}

; ---------------------------------------------------------------- helpers

Function Log(String asLine) global
	Debug.TraceUser("EATBench", asLine)
EndFunction

Float Function Now() global
	Return Utility.GetCurrentRealTime()
EndFunction

Function Report(String asName, Float afStart, Int aiCalls) global
	Float fMs = (Now() - afStart) * 1000.0
	Float fPer = 0.0
	If aiCalls > 0
		fPer = fMs / aiCalls
	EndIf
	Log(asName + ": " + aiCalls + " calls, " + fMs + " ms total, " + fPer + " ms per call")
EndFunction

; Minutes of real play time in this save: survives a crash in the middle of a run, unlike a script variable.
Int Function Minutes() global
	Return (Game.GetRealHoursPassed() * 60.0) as Int + 1
EndFunction

; ---------------------------------------------------------------- the whole run (the bench key calls this)

; Everything in order, never two tests at once: script engine, then the network tests with the partner, then a box.
; A second press while a run is going is ignored (a run older than 20 minutes counts as finished: a crash or quit).
Function Run(Int aiReps = 2000) global
	Debug.OpenUserLog("EATBench")
	; bench:busy is never saved (the plugin keeps bench:* values out of saves), but a partner's save can be far ahead or
	; behind in play time: only a run started in this session, less than 20 minutes ago, counts.
	Int iBusy = EnderalAllTogether.GetSharedValue("bench:busy", 0)
	Int iNow = Minutes()
	If iBusy > 0 && iNow >= iBusy && iNow - iBusy < 20
		Debug.Notification("EATBench is already running: wait for its message box")
		Return
	EndIf
	EnderalAllTogether.ShareValue("bench:busy", Minutes())
	Debug.Notification("EATBench running (a few minutes), don't touch anything...")
	Utility.Wait(1.0) ; let the notification and the key press settle

	ScriptTests(aiReps)

	Bool bNetwork = EnderalAllTogether.IsLoaded() && EnderalAllTogether.InCoop()
	String sNetwork = "skipped: not in co-op"
	If bNetwork
		Debug.Notification("EATBench: network tests with the party...")
		If WaitForPartner() ; also asks the partner's game to start answering
			Ping(50)
			Burst(10)
			Burst(30)
			sNetwork = "done"
		Else
			sNetwork = "skipped: no partner answered (are you in a party, with the same build?)"
			Log("Network tests skipped: no partner answered in 20 s")
		EndIf
		EnderalAllTogether.ShareValue("bench:listen", 0) ; the partner stops listening
	EndIf

	EnderalAllTogether.ShareValue("bench:busy", 0)
	Log("==== all done (network tests " + sNetwork + ")")
	Debug.MessageBox("EATBench finished.\n\nScript tests: done\nNetwork tests: " + sNetwork + "\n\nResults: My Games/Skyrim Special Edition/Logs/Script/User/EATBench.0.log")
EndFunction

; ---------------------------------------------------------------- script engine

Function ScriptTests(Int aiReps) global
	Actor kPlayer = Game.GetPlayer()
	Log("==== Run " + aiReps + " | SKSE " + SKSE.GetVersion() + "." + SKSE.GetVersionMinor() + "." + SKSE.GetVersionBeta() + \
		" | PapyrusTweaks plugin version " + SKSE.GetPluginVersion("PapyrusTweaks") + \
		" | EAT loaded " + EnderalAllTogether.IsLoaded() + " | in co-op " + EnderalAllTogether.InCoop() + \
		" | designated " + EnderalAllTogether.IsDesignatedPlayer())

	; A: pure Papyrus, no natives. Shows iMaxOpsPerFrame.
	Float t = Now()
	Int i = 0
	Int x = 0
	While i < aiReps * 10
		x = (x + i * 7) % 1013
		i += 1
	EndWhile
	Report("A pure script ops (x10)", t, aiReps * 10)

	; B: vanilla read-only natives. Faster with bSpeedUpNativeCalls.
	t = Now()
	i = 0
	Float fHealth = 0.0
	While i < aiReps
		fHealth = kPlayer.GetActorValue("Health")
		i += 1
	EndWhile
	Report("B GetActorValue (read)", t, aiReps)

	t = Now()
	i = 0
	Form kForm = None
	While i < aiReps
		kForm = Game.GetForm(0x0000000F)
		i += 1
	EndWhile
	Report("B Game.GetForm (read)", t, aiReps)

	; C: our own natives.
	If EnderalAllTogether.IsLoaded()
		t = Now()
		i = 0
		Int v = 0
		While i < aiReps
			v = EnderalAllTogether.GetSharedValue("bench:none", 0)
			i += 1
		EndWhile
		Report("C EAT GetSharedValue", t, aiReps)

		t = Now()
		i = 0
		Bool b = False
		While i < aiReps
			b = EnderalAllTogether.IsDesignatedPlayer()
			i += 1
		EndWhile
		Report("C EAT IsDesignatedPlayer", t, aiReps)
	EndIf

	; D: state changes on 20 objects (each costs a frame without the main-thread queue).
	ObjectReference[] kObjs = new ObjectReference[20]
	Form kGold = Game.GetForm(0x0000000F)
	i = 0
	While i < 20
		kObjs[i] = kPlayer.PlaceAtMe(kGold, 1, False, True) ; disabled: nothing visible, nothing to pick up
		i += 1
	EndWhile
	Int iWrites = aiReps / 10
	If iWrites < 20
		iWrites = 20
	EndIf
	; Positions read once, so this measures SetPosition alone (the old version also paid 3 reads per call).
	Float fX = kPlayer.GetPositionX()
	Float fY = kPlayer.GetPositionY()
	Float fZ = kPlayer.GetPositionZ() - 500.0
	t = Now()
	i = 0
	While i < iWrites
		kObjs[i % 20].SetPosition(fX + (i % 20) * 10.0, fY, fZ)
		i += 1
	EndWhile
	Report("D SetPosition (write)", t, iWrites)

	t = Now()
	i = 0
	While i < iWrites
		kObjs[i % 20].SetScale(1.0 + (i % 2) * 0.01)
		i += 1
	EndWhile
	Report("D SetScale (write)", t, iWrites)

	i = 0
	While i < 20
		kObjs[i].Delete()
		i += 1
	EndWhile

	; E: the pattern of a vision start: 3 calls on each of 10 objects, as a scene would do it.
	t = Now()
	i = 0
	While i < 10
		ObjectReference kRef = kPlayer.PlaceAtMe(kGold, 1, False, True)
		kRef.SetScale(1.01)
		kRef.Delete()
		i += 1
	EndWhile
	Report("E scene pattern (10 refs x 3 calls)", t, 30)
EndFunction

; ---------------------------------------------------------------- party round trip

; Asks the partner's game to answer ("bench:listen" = a fresh token: its EnderalAllTogether.OnShared starts Answer) and
; waits until it echoes a ping. Both are sent again every 2 s with new values (a lost message, or a game that was busy
; aligning with the party, doesn't stop the run); a newer token replaces the partner's earlier answerer, so only one
; ever runs. Up to 20 s.
Bool Function WaitForPartner() global
	Int n = Utility.RandomInt(1, 100000) * 1000 + 777
	Float t = Now()
	Float fResend = t
	While Now() - t < 20.0
		If Now() >= fResend
			fResend = Now() + 2.0
			n += 1 ; new values, so the partner sees changes
			EnderalAllTogether.ShareValue("bench:listen", Utility.RandomInt(1, 1000000000))
			EnderalAllTogether.ShareValue("bench:ping", n)
		EndIf
		Utility.Wait(0.05)
		If EnderalAllTogether.GetSharedValue("bench:pong", -1) == n
			Log("partner answered after " + ((Now() - t) * 1000.0) + " ms")
			Return True
		EndIf
	EndWhile
	Return False
EndFunction

; Sends "bench:ping" = n and waits until the partner's echo "bench:pong" = n comes back. Measured on this game's clock
; only, so the two games' clocks don't need to agree. Includes up to one frame of polling on each side.
Function Ping(Int aiCount = 50) global
	If !EnderalAllTogether.IsLoaded() || !EnderalAllTogether.InCoop()
		Return
	EndIf
	Int iBase = Utility.RandomInt(1, 100000) * 1000 ; fresh numbers each run, so an old echo never counts
	Log("==== Ping " + aiCount)
	Float fMin = 100000.0
	Float fMax = 0.0
	Float fSum = 0.0
	Int iOk = 0
	Int i = 1
	While i <= aiCount
		Int n = iBase + i
		Float t = Now()
		EnderalAllTogether.ShareValue("bench:ping", n)
		While EnderalAllTogether.GetSharedValue("bench:pong", -1) != n && Now() - t < 3.0
			Utility.Wait(0.001)
		EndWhile
		Float fMs = (Now() - t) * 1000.0
		If EnderalAllTogether.GetSharedValue("bench:pong", -1) == n
			iOk += 1
			fSum += fMs
			If fMs < fMin
				fMin = fMs
			EndIf
			If fMs > fMax
				fMax = fMs
			EndIf
			Log("ping " + i + ": " + fMs + " ms")
		Else
			Log("ping " + i + ": lost (no echo in 3 s)")
		EndIf
		i += 1
	EndWhile
	If iOk > 0
		Log("Ping summary: " + iOk + "/" + aiCount + " back, min " + fMin + " ms, avg " + (fSum / iOk) + " ms, max " + fMax + " ms")
	Else
		Log("Ping summary: nothing came back")
	EndIf
EndFunction

; aiSize values at once, then one ping: how long until its echo. Shows queueing (one message per tick on the old
; build) and drops (the server allows 20 plugin messages per second per player, burst 40).
Function Burst(Int aiSize = 10) global
	If !EnderalAllTogether.IsLoaded() || !EnderalAllTogether.InCoop()
		Return
	EndIf
	Utility.Wait(2.0) ; let the previous test's messages drain and the server's allowance refill
	Int iBase = Utility.RandomInt(1, 100000) * 1000
	Float t = Now()
	Int i = 1
	While i <= aiSize
		EnderalAllTogether.ShareValue("bench:burst" + i, iBase + i)
		i += 1
	EndWhile
	EnderalAllTogether.ShareValue("bench:ping", iBase + 999)
	While EnderalAllTogether.GetSharedValue("bench:pong", -1) != iBase + 999 && Now() - t < 10.0
		Utility.Wait(0.001)
	EndWhile
	If EnderalAllTogether.GetSharedValue("bench:pong", -1) == iBase + 999
		Log("Burst of " + aiSize + " + ping: " + ((Now() - t) * 1000.0) + " ms until the echo")
	Else
		Log("Burst of " + aiSize + " + ping: no echo in 10 s (messages lost)")
	EndIf
EndFunction

; The partner's side, started by EnderalAllTogether.OnShared when "bench:listen" gets a new token: echoes every
; "bench:ping" back as "bench:pong" while that token is current (the benching game sets 0 when it's done, a newer token
; replaces this one). Polls once per frame. At most 10 minutes.
Function Answer(Int aiToken) global
	If !EnderalAllTogether.IsLoaded()
		Return
	EndIf
	Int iLast = EnderalAllTogether.GetSharedValue("bench:ping", -1) - 1 ; the ping that came with the token counts too
	Float t = Now()
	Bool bShown = False
	While Now() - t < 600.0 && EnderalAllTogether.GetSharedValue("bench:listen", 0) == aiToken
		Int n = EnderalAllTogether.GetSharedValue("bench:ping", -1)
		If n != iLast
			iLast = n
			EnderalAllTogether.ShareValue("bench:pong", n)
		EndIf
		If !bShown
			bShown = True
			Debug.Notification("EATBench: answering your partner's network tests...")
		EndIf
		Utility.Wait(0.001)
	EndWhile
	If EnderalAllTogether.GetSharedValue("bench:listen", 0) == 0
		Debug.Notification("EATBench: partner's network tests over")
	EndIf
EndFunction

; Manual answering for afSeconds (the old Listen key, off by default).
Function Listen(Float afSeconds = 300.0) global
	Int iLast = EnderalAllTogether.GetSharedValue("bench:ping", -1)
	Float t = Now()
	While Now() - t < afSeconds
		Int n = EnderalAllTogether.GetSharedValue("bench:ping", -1)
		If n != iLast
			iLast = n
			EnderalAllTogether.ShareValue("bench:pong", n)
		EndIf
		Utility.Wait(0.001)
	EndWhile
EndFunction
