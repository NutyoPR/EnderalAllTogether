# Where our quest fixes apply again

Every fix Enderal AllTogether already has is one of a handful of tricks. This lists the other places in Enderal's
scripts with the same problem, found by scanning all 4808 compiled scripts (4506 of them used by Skyrim.esm or
Forgotten Stories) and build/inventory from tools/scene_inventory.py. Checked by reading the disassembly of each
hit, not play-tested. 2026-12-19.

## Patched now (the safe part)

Only fixes that change nothing in solo play and nothing for a party that stays together; everything that changes who
moves the story, or touches many quests at once, waits for the scene logs from a playtest.

- Late locks (section 5): MQ13b elevator and MQ13c capsule launch are skipped when the leader's stage is already done
  (the MQ06 way: run late, they would slide the player 500 units up or 15,000 down after the stage had moved them on);
  MQP02's AI walk, NQ26's walking camera, MQ11a's tower doors and MQ11b's escape door run as before and are released
  right after if the releasing stage is already done.
- Story teleport (section 6): NQ07's boat to Kor shares the travel.
- Activations (section 2): the FS dismantling bench, Ketaron's theft (MQ11c) and MQ07a's riddle chain act only for the
  player who used them (the chain still moves on every game).

Looked at and left alone for now:

- MQ11a's "port back" lines: the two towers can be done by different players at once, and pulling the partner to the
  main hall would cut off their own tower. MQ09a's bench: moving the partner onto the same marker could block the scene.
- `_00E_PlaceableGrammophonPlay` already checks who used it (the scan missed it).
- `_00E_LiftPlayerHookScript` is activated by its lever, not by a player: a player guard would stop the lift.
- `_00E_Phasmalist_Soul`: a guard changes who gets the soul for FS_NQ09's count, not just a message. Needs data.

## 1. Wait until the book is closed (Skyrim Souls)

25 scripts patched. Every other `OnRead` in the game is either patched or harmless (`_00E_FS_VoicedLetterScript`
already waits for the Book Menu to close). **Nothing left.**

## 2. Run an activation only for the player who used it

Skyrim Together replays an activation on the other games with the user's copy as the activator; a script that then
acts on `Game.GetPlayer()` hits whoever is local there. Fixed in the critter jars, Ryneus' dog, the skull sphere,
the gambling table, the house board and the chairs.

| Script | What goes wrong on the partner's game | Fix |
|---|---|---|
| `_00E_FS_Dismantle_Workbench` | dismantles the *partner's* equipped weapons | guard |
| `_00E_MQ11c_KetaronStealScript` | takes the item from the partner too | guard |
| `_00E_Phasmalist_Soul` (FS_NQ09) | the soul is counted on every game | guard + shared count |
| `_00E_PlaceableGrammophonPlay` | the volume message box pops up on the partner's screen | guard |
| `_00E_LiftPlayerHookScript` | partner's controls locked when someone else uses the lift | guard |
| `_00E_MQ07a_RiddleChain` | partner AI-driven when someone else pulls the chain | guard |
| `_00E_FS_NQ06_PuzzleLeverScript`, `_00E_SecretPressurePlates` | the riddle global moves on every game; with globals shared it can count twice | check, then guard the counter only (the lever has to animate everywhere) |
| `_00E_MQ08AltarScript` | removes the sigil stone from the partner (only one exists) and shakes their camera | low |
| `_00E_MQ04_LeverBlockSC`, `_00E_MQ07a_SC5_ButtonSC`, `_00E_MQ11a_LeverSC`, `_00E_WishingWell_FailsaveSC`, `_00E_FS_NQR05_FatherDeathSC` | "doesn't budge"-style messages shown to the partner | cosmetic |

Stage sets in replayed activations (MQ12b gears, MQ17 button, MQP02 lantern) are harmless: the stage is already
done.

## 3. Effects copied to the partner's copy of you

Skyrim Together puts a player's spell effects on their copy on the other games, where the script's
`Game.GetPlayer()` is someone else. Fixed in Flashpowder, Ghostwalk, the affinities, Mesmerize, Eye of the Storm and
the icecap potion. Unguarded `OnEffectStart`/`OnEffectFinish` that act on the player:

- perks and spells added to the wrong player: `_00E_A0_ShadowOfTheWindScript`, `_00E_A1_QyraiStanceSC`,
  `_00E_A1_SkaraggStanceSC`, `_00E_Affinity_DarkkeeperBoost`, `_00E_A2_DanceOfBladesSC` (finish)
- teleports and items: `_00E_Teleport_Mark` (moves a marker to the player), `_00E_Teleport_SuntempleME`,
  `_00E_TeleportationMEScript`, `_00E_FS_SpectralChestSC`
- talents: `_00E_A1_DevourSoulSC`, `_00E_A1_OnslaughtSC`, `_00E_A2_PrimalForceSC` (places and moves things),
  `_00E_A2_PrimalForceExtraDmgSC`, `_00E_A2_StarlingDummyDetSC`, `_00E_ShadowTongueOil_CastSC`
- screen effects and messages: `_00E_CapitalCityUalJaanVuulPotionSC`, `_00E_Phasmalist_SeeSouls`,
  `_00E_Phasmalist_Transmute`, `_00E_Theriantrophist_SummonLabSC`, `_00E_PerkExhaustionME` (finish)
- quest effects: `_00E_MQ01_KillerArrow02Script`, `_00E_MQ04_LishariRitualEffectScript`,
  `_00E_MQ16_WeakenedAbilitySP` — probably only ever on the player, check before touching

Each needs a look at whether Skyrim Together copies that effect at all (self-cast talents yes); the fix is the same
`akTarget == Game.GetPlayer()` guard.

## 4. Share a release (`ShareRelease`)

Only `_00E_VisionControl` and MQ03 call it, though the README promises it for every cutscene, vision and fade.
Enderal's two generic release helpers don't:

- `_00E_Func_AIWalk.PlayerAIWalkStop`: 30 scripts release the AI walk through it
- `_00E_FadeToBlackControl.FadeToBlackBack`

Patching those two covers every quest that uses them.

## 5. A lock that a scene starts and only a stage releases (the MQ06 vision)

Stage releases come from the leader; a member whose own scene is behind gets the lock afterwards and keeps it. From
build/inventory/risks.md, 24 such locks; after checking what sets each releasing stage:

| Quest | Lock | Started by | Released only by |
|---|---|---|---|
| MQ06 | High One vision | SC1 phase 10 end | stage 15 (**fixed**, b8de469) |
| MQ13b | controls and activation off (elevator) | SC08 phase 6 end | stage 80, set by SC08 phase 7 end |
| MQP02 | player AI-driven | SC4 phase 2 end, phase 5 start | stage 105, set by a line in SC5 |
| NQ26 | controls and activation off | SC2 phase 4 end | stage 70, set by SC3 phase 2 end |
| MQ11a | both tower doors blocked | SC08 phase 8 end | stage 115, set by the leader's dialogue line |
| MQ13c | player ghost | SC09 phase 5 start | stage 125, set in the same fragment |
| MQ11b | escape door blocked | SC03 phase 4 end, SC04 phase 3 end | stage 250, two scenes later or a line |
| MQ06 | bed blocked | SC1 phase 1 start | stages 20, 31 (long after: low risk) |

False alarms: MQ10a (its release, stage 5, comes before the scene), MQ12c (a fade that ends itself), MQ17 (an
effect that ends after 55 s). Unknown: NQ_G_07Dijaam's door, released by stage 75, which no fragment sets.

Fix: the fragment runs as before, then releases the lock if the releasing stage is already done.

## 6. Bring the party on a story teleport (`ShareTravel`)

A teleport in a player conversation's line only runs on the speaker's game. Fixed in FS_NQ02 and FS_NQR03. Same
shape:

- NQ07, line 753D5: the trip to the Isle of Kor (`MovePlayerToKor`)
- MQ11a, lines EA775, EA77E, EA7AB: `PortPlayerBack`
- MQ09a, line E99ED: `PrepareOstianTalk`

Teleports in scene lines (CQC05, MQ01, MQ07A) run on every game's own scene: probably fine.

## 7. A stage only the leader's arrival may set (MQ02)

Stages whose fragment locks or teleports the player and that no fragment sets: 35. Set from trigger boxes and hits,
so a partner running ahead sets them for everyone:

- MQ07b stage 51 (teleport), `_00E_MQ07b_QuestBoxSC.OnTriggerEnter`
- MQ17 stage 25 (teleport), `_00E_MQ17_PortalSC.OnTriggerEnter`
- NQ15 stage 150 (lock), `_00E_NQ15TrigBoxHouse.OnTrigger`
- MQ05 stage 140 (lock), `_00E_MQ05_AixonAttackScript.OnHit`

The rest are set by activations (a player's choice, the party going along is likely right) or by Enderal's generic
set-stage triggers, whose stage numbers are in the plugin's script properties: those still need mapping.

## Not reused here

The respawn/fever fix, shared values for counters, travel by Myrad, the designated player for NQ15's scene setup and
NQ29's fight. Where else "only one game moves the NPCs and starts the scene" is needed is for the scene logs to show.
