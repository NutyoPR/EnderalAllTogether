Scriptname EATBench Hidden
{Enderal AllTogether benchmark. Run from the console:
   cgf "EATBench.Run" 2000      script engine timings on this game
   cgf "EATBench.Ping" 50       round-trip time to the party (needs a partner in the session)
 Results: Documents/My Games/<game>/Logs/Script/User/EATBench.0.log}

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

; ---------------------------------------------------------------- script engine

Function Run(Int aiReps = 2000) global
	Debug.OpenUserLog("EATBench")
	Actor kPlayer = Game.GetPlayer()
	Log("==== Run " + aiReps + " | SKSE " + SKSE.GetVersion() + "." + SKSE.GetVersionMinor() + "." + SKSE.GetVersionBeta() + \
		" | PapyrusTweaks plugin version " + SKSE.GetPluginVersion("PapyrusTweaks") + \
		" | EAT loaded " + EnderalAllTogether.IsLoaded() + " | in co-op " + EnderalAllTogether.InCoop())
	Debug.Notification("EATBench running, don't touch anything...")
	Utility.Wait(1.0) ; let the notification and the console settle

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

	; C: our own natives. Faster on the thread-safe build (fast registration), with or without Papyrus Tweaks.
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

	; D: state changes on 20 objects. Stay a frame each (excluded); faster only with the rewrite's main-thread queue.
	ObjectReference[] kObjs = new ObjectReference[20]
	Form kGold = Game.GetForm(0x0000000F)
	i = 0
	While i < 20
		kObjs[i] = kPlayer.PlaceAtMe(kGold, 1, False, True) ; disabled: nothing visible, nothing to pick up
		i += 1
	EndWhile
	Int iWrites = aiReps / 10 ; state changes cost a frame each: keep the run short
	If iWrites < 20
		iWrites = 20
	EndIf
	t = Now()
	i = 0
	While i < iWrites
		kObjs[i % 20].SetPosition(kPlayer.GetPositionX() + (i % 20) * 10.0, kPlayer.GetPositionY(), kPlayer.GetPositionZ() - 500.0)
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

	Log("==== done")
	Debug.Notification("EATBench done: Logs/Script/User/EATBench.0.log")
EndFunction

; ---------------------------------------------------------------- party round trip

; Sends "bench:ping" = n and waits until the partner's echo "bench:pong" = n comes back. Measured on this game's clock
; only, so the two games' clocks don't need to agree. Includes up to one frame of polling on each side.
Function Ping(Int aiCount = 50) global
	Debug.OpenUserLog("EATBench")
	If !EnderalAllTogether.IsLoaded() || !EnderalAllTogether.InCoop()
		Log("Ping: not in co-op, nothing to measure")
		Debug.Notification("EATBench: not in co-op")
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
	Debug.Notification("EATBench ping done: " + iOk + "/" + aiCount)
EndFunction

; Burst: 10 values at once, then waits for the echo of the last one. Shows queueing (one message per tick today).
Function Burst(Int aiSize = 10) global
	Debug.OpenUserLog("EATBench")
	If !EnderalAllTogether.IsLoaded() || !EnderalAllTogether.InCoop()
		Log("Burst: not in co-op")
		Return
	EndIf
	Int iBase = Utility.RandomInt(1, 100000) * 1000
	Float t = Now()
	Int i = 1
	While i <= aiSize
		EnderalAllTogether.ShareValue("bench:burst" + i, iBase + i)
		i += 1
	EndWhile
	EnderalAllTogether.ShareValue("bench:ping", iBase + 999)
	While EnderalAllTogether.GetSharedValue("bench:pong", -1) != iBase + 999 && Now() - t < 5.0
		Utility.Wait(0.001)
	EndWhile
	Log("Burst of " + aiSize + " + ping: " + ((Now() - t) * 1000.0) + " ms until the echo")
EndFunction

; Run on the partner's game before Ping/Burst: echoes every "bench:ping" back as "bench:pong" for afSeconds.
; Polls once per frame, so the measured round trip includes up to one frame here too.
Function Listen(Float afSeconds = 120.0) global
	If !EnderalAllTogether.IsLoaded()
		Debug.Notification("EATBench: Enderal AllTogether not loaded")
		Return
	EndIf
	Debug.Notification("EATBench listening for " + (afSeconds as Int) + " s")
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
	Debug.Notification("EATBench stopped listening")
EndFunction
