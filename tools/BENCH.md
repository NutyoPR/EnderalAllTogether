# EATBench: measuring script speed and sync

## Install
1. `EATBench.pex` ships in `mod/Scripts` of the debug builds (source: `mod/Source/Scripts/EATBench.psc`).
2. Keys, set in `SKSE/Plugins/EnderalAllTogether.ini` under `[Debug]` (0 = off), work only in gameplay (no menu,
   console or chat open):

   | Key | Call |
   |---|---|
   | `[` (26) | `EATBench.Run(2000)` |
   | `]` (27) | `EATBench.Ping(50)` |
   | `;` (39) | `EATBench.Listen(300)` |
   | `'` (40) | `EATBench.Burst(10)` |

   The console still works too: `cgf "EATBench.Run" 2000` (and other sizes, e.g. `cgf "EATBench.Burst" 30`).
   The plugin logs each key press in `EnderalAllTogether.log` (`bench key: EATBench.Run`).
3. For Ping/Burst: on the partner's game press `;` (Listen) first, then `]` / `'` on yours. (Not the F-row: F9 is
   quickload, and 60% keyboards have no F-row.)
4. Both games need the same build. Use a **throwaway save**: bench keys are kept in the co-save.

## Logging (vanilla Papyrus + STR is enough)
Enderal profile ini (`Enderal.ini` / `Skyrim.ini` in the MO2 profile), section `[Papyrus]`:
```ini
bEnableLogging=1
bEnableTrace=1
bLoadDebugInformation=1
```
- Results: `Logs/Script/User/EATBench.0.log`. Papyrus' own log only has second timestamps, so the bench writes its
  own millisecond numbers.
- Ping is measured on the sender's clock only (round trip), so the two games' clocks don't need to agree.
- `Papyrus.0.log`: look for stack dumps and errors during the runs.
- Skyrim Together log (`overwrite/SkyrimTogetherReborn`): disconnects, hook errors.
- Turn logging back off after testing (it costs a little).

## Two instances on one PC
- Both games in one Wine prefix share `Documents/My Games/...`, so they **overwrite each other's logs**
  (Papyrus, SKSE, EATBench). Use two prefixes (copy the Fluorine prefix) or run the second game on Poookie's PC.
- Two games plus a local server compete for CPU. Fine for ping (local server: near 0 network latency, so you see
  pure tick and queue delay). For `Run` the second game stays in the same cell, out of menus (see Runs); that costs
  some CPU, so compare runs only against runs made the same way.
- The server needs `Gameplay:bAllowConsoleCommands = true` (the default) or `cgf` is blocked while connected.
- Same cell for both: a quiet interior with few NPCs (the player house works). Cap both at 60 fps (MangoHud).

## Runs
Note fps (MangoHud) for every run. Same save, same cell, same spot.

| # | Build | Papyrus Tweaks | Command |
|---|---|---|---|
| 1 | current main | off (remove the DLL) | `cgf "EATBench.Run" 2000` |
| 2 | current main | on, defaults, `iMaxOpsPerFrame=500` | same |
| 3 | current main | on, `iMaxOpsPerFrame=1000`, speed-up on, recommended exclusions | same |
| 4 | thread-safe natives (merged in main since PR #2: same as 3) | as 3 | same |
| 5 | after tasks 1 + 1b | as 3 | same |
| 6 | after tasks 1 + 1b | off | same (should still be fast) |

Run every row twice: once from the **party leader's** game, once from the **member's**. The leader's game runs the
NPCs' AI and the scenes, so its script engine is busier; `IsDesignatedPlayer` also takes a different path on each.
Keep the other game idle in the same cell (not in a menu) so its share of the world stays realistic. Log which role
each run was in.

Sync, two games in the session, also from both sides (leader → member and member → leader):

| # | Build | Commands |
|---|---|---|
| S1 | current main | `cgf "EATBench.Ping" 50`, then `cgf "EATBench.Burst" 10` |
| S2 | after task 1 (60 Hz, drained queue) | same |

`Listen` polls once per frame, so each round trip includes up to one extra frame on the partner. That's the same
in every run, so before/after comparisons hold; the absolute ping is a frame or two pessimistic.
Burst: the server allows 20 plugin messages/s per player (burst 40) and silently drops the rest, so a `Burst` above
~35 on the current build loses values; after task 1 (packing) it shouldn't.

Expect today: ping roughly 100–250 ms (up to one 100 ms tick on each side plus polling), burst about 1.1 s or more
(one message per tick). After task 1: ping near 2–3 frames, burst about the same as one ping.

## Reading the numbers
- `A`: pure script work. Changes with `iMaxOpsPerFrame`.
- `B`: read-only vanilla natives. About one frame per call without the speed-up (e.g. ~16.7 ms at 60 fps); a small
  fraction of that with it.
- `C`: our natives. A frame per call on main; near zero on the thread-safe branch, with or without Papyrus Tweaks.
  `IsDesignatedPlayer` stays a frame per call until 1b.a, unless Papyrus Tweaks speeds it up.
- `D`/`E`: state changes. A frame per call in every config today; this is what the main-thread queue fixes
  (the bench measures the Papyrus pattern; add a batched native version to it when 1b.b exists).
- Speed-up = run 1 ms / run N ms per test. Frames per call = ms per call / frame time.

`cgf` is the vanilla console command for calling a global Papyrus function. If it isn't recognized in your build,
bind `EATBench.Run` to a key through the plugin instead.
