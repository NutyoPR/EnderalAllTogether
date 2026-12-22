# Cutscenes in co-op: inventory and MQ06

Step 1 of fixing cutscenes: see what they do to the player and where they come apart, before changing how they run.

## How a cutscene runs in a party

- **Quest stages** come from the leader: Skyrim Together sets a stage on every game, and each game runs its own copy
  of that stage's fragment (QF_*).
- **Scenes** run on every game separately, each paced by its own copy of the NPCs. An NPC's AI runs on the game that
  owns it, which is whoever loaded the cell first, not always the leader. A scene's phase fragments (SF_*) run on each
  game when that game's copy of the scene gets there.
- **Dialogue line fragments** (TIF_*) run only on the game where the line is spoken. For the player's own
  conversations, that's one game. When such a fragment sets a stage, Skyrim Together then sets it everywhere.

So when a cutscene takes something from the player in one kind of fragment and gives it back in another, the two can run
in the wrong order on the other games, or the release never runs there at all.

## The tools

```
python3 -I tools/scene_inventory.py build/scripts/pex/scripts "<Enderal Data>/Skyrim.esm" build/inventory [MQ NQ ...]
python3 -I tools/esm_fragments.py "<Enderal Data>/Skyrim.esm" [<form ID> ...]   # which fragment runs at which stage/phase/line
python3 -I tools/pex_dis.py <file.pex> [<function>]                             # disassembly with variable types
```

`build/scripts/pex/scripts` comes from tools/build_scripts.sh. The inventory reads every quest stage, scene and dialogue
line fragment and follows calls into Enderal's helpers (_00E_Func_AIWalk, _00E_VisionControl, _00E_FadeToBlackControl,
the _00E_*_Functions scripts) up to four calls deep. It lists:

- controls, the AI-driven player, camera, first-person geometry
- screen effects (image space modifiers) and FadeOutGame
- teleports of the player, alpha and ghost, BlockActivation
- scenes started or stopped, stages set, Utility.Wait

It writes three files:

- `inventory.md`: by quest, every fragment and what it does.
- `risks.md`: every lock that only some other fragment releases. **stage/scene** marks a lock and its release on
  different sides.
- `effects.tsv`: one row per effect.

Screen effects that are animated and end by themselves within 30 s (fades, `_00E_WakeUp`) don't count as locks. The
effects that do count are the ones that hold until a script removes them (FadeToBlackHoldImod, the MQ06 vision loop).

As of this commit: 118 quests, 5009 effects, 782 locks released only in another fragment. The quests with the most
stage/scene locks are MQ17 (43), MQ06 (31), MQ07A (29), CQC05 (28), MQ11a (28), NQ15 (24) and MQP02 (22). Not every
listed lock is a bug: many are released by the very next stage, which runs on every game. They are the places to look
first.

## MQ06: the High One vision (red screen, no activation)

From the fragment records and scripts:

| When | Runs where | What it does |
|---|---|---|
| scene MQ06_SC1_PlayerEncountersHighOne (D24B7) phase 10 end | each game's own scene | `TurnActorsTranslucent`: plays `_00E_MQ06_HighOneVisionIntro` (2 s), then PopTo `_00E_MQ06_HighOneVisionLoop`, which holds until removed |
| dialogue line D8E4A (topic D8E42, MQ06_D1, only at stage 10), line end | only the game where the player talks | sets stage 15 |
| stage 15 | every game | `EndVision`: controls and **activation off**, BlockActivation on Tealor, Natara, Calia, Sirius and Konstantin, PopTo the vision loop into FadeToBlackHoldImod, then 4.1 s of Waits and stage 20 |
| stage 20 | every game | `SetUpReal`: the player to the bed, `PlayerAIWalk` (AI-driven, controls off), ForceStart MQ06_SC2_PlayerWakesUp (D8E9E) |
| scene MQ06_SC2_PlayerWakesUp phase 1 end | each game's own scene | sets stage 21 |
| stage 21 | every game | `FadeBackReal`: removes the black, unblocks the five NPCs, then (after 5 s of Waits and the player activating the bed) `PlayerAIWalkStop`, which turns controls back on |

Nothing else removes `_00E_MQ06_HighOneVisionLoop`: only `EndVision`'s PopTo (stage 15) does.

**The member's red screen (proven).** In the member's Papyrus log (01:34:42), `TurnActorsTranslucent` ran from the
member's own copy of the scene, with errors on Tealor (98CAC: no 3D, no AI process there). At 01:34:44, two seconds
later, stage 20's `SetUpReal` ran. Stage 15 takes at least 4.1 s before it sets 20, so on the member `EndVision` had
already started before its scene even began the vision. The leader's game spoke line D8E4A first and set stage 15 for
everyone. `EndVision` popped a vision loop that wasn't there yet. Two seconds later the member's scene applied the loop,
and nothing ever removes it after that.

**No activation on either game (likely, not proven).** Activation comes back only in stage 21, which only the wake-up
scene sets (phase 1 end), on whichever game gets that far. Neither game got its controls back, so most likely neither
copy of MQ06_SC2_PlayerWakesUp finished phase 1. The scene's actors are Calia and Dunwar, and they may be owned by the
other game. The member's log also has "Received a latent return for stack 0, but stack is no longer running" right
after `SetUpReal` (01:34:45). A script whose Wait never returns stops there, and if that's `FadeBackReal` it never
reaches `PlayerAIWalkStop`. These errors show up 35 times in that night's two logs. Whether Open Papyrus causes them isn't known yet. The scene logger
below tells which one it is: whether SC2 began and ended on each game, and whether stage 21 arrived.

**The red screen is fixed** (`MQ06StartVision` in EnderalAllTogether.psc): everyone in the room gets the vision with the
leader, not once stage 15 is done, and it's removed again if stage 15 comes during its 2 s intro.

Fix idea for the missing activation, for after the logs:

- If SC2 stalls on the game that doesn't own its NPCs, have the leader's stage 21 carry everyone past it (stages already
  sync), or set 21 from `SetUpReal` after a timeout.

The unstuck key (End by default, coop-scene-fixes) already clears the leftover loop and gives controls back.

## The scene logger (src/SceneLog.cpp)

It writes the story's timeline to EnderalAllTogether.log, only on changes:

```
scene D24B7 begins (quest 2EBA4 stage 10, member, with the player)
scene D24B7 phase 10 ends
quest 2EBA4 stage 15 (member)
scene D24B7 ends (quest 2EBA4 stage 20, member, with the player); player: movement off, activation off
player still has activation off 8s after the last scene with them ended (scene D24B7, member)
```

Phase numbers are the event's own index, which should count from 0 like tools/esm_fragments.py, so a log line can be
looked up in inventory.md. The first log will confirm that. The
leftover check runs 8 s after the last scene with the player ends, once that scene's fragments have had time to run
their fades and Waits.

Screen effects aren't in the log: the game keeps no list of active image space modifiers that a plugin can read. Seeing
them needs a hook on Apply/Remove, left for a later step.

Not decided yet (Step 2): "the leader's scene drives everyone". Scene NPCs belong to whoever loaded the cell first, and
skipping a member's phases would also skip that game's own SF_* world changes. The logs from a playthrough decide where
that's worth doing.
