# Enderal AllTogether

*Enderal co-op, properly: fixes and sync for playing Enderal SE with Skyrim Together.*

Skyrim Together syncs players, NPCs and quest stages, but Enderal keeps a lot of its story in places Skyrim Together
doesn't look, and some of its scripts assume there is only one player. Enderal AllTogether fixes both.

## Requirements
- Enderal SE (tested on 2.1.4, Skyrim 1.7.104), SKSE64, Address Library
- **Skyrim Together built from absol89's API-Together fork**, which provides the plugin API this mod uses.
  Without it, the sync plugin stays inactive (the script fixes still work).
- Both players need the mod.

## Papyrus Tweaks NG (optional, recommended)
The mod is fast without it: every native of the plugin runs straight away on the script thread, and state changes that
must happen on the main thread (a vision's actors) are batched into one frame. Papyrus Tweaks NG makes Enderal's own
scripts faster too. Recommended settings, the same ini on every player:

```ini
[VM Tweaks (Tweaks that directly alter the script engine)]
iMaxOpsPerFrame = 1000
iStackDumpTimeoutMS = 15000

[Experimental]
bSpeedUpNativeCalls = true
sScriptClassExclusions = <defaults>
sScriptMethodPrefixesToExclude = <defaults>, Spline, Interrupt, Replace
bBypassCorruptSaveMessage = false
bIgnoreMemoryLimit = false
```
- `Spline, Interrupt, Replace` cover state-changing natives the defaults miss (`SplineTranslateTo`, `InterruptCast`,
  SKSE's `ReplaceHeadPart`); `TranslateTo` is already covered by the default `Translate`. Skyrim Together hooks state
  changes (activation, inventory, position...), which must stay on the main thread.
- Versions: Skyrim 1.7.x needs 4.2.1 or newer (4.1.1 has no 1.7 support); 1.5.97 / 1.6.1170 use 4.1.1. 4.2.1 is
  marked experimental and skips its debug-info hooks on 1.7: keep `bLoadDebugInformation=1` in the game's ini.
- Builds before this one: also add `EnderalAllTogether` to `sScriptClassExclusions`. From this build on it isn't
  needed: `IsDesignatedPlayer` reads a snapshot and is safe on any thread.

## What it does

**Script fixes** (145 scripts)
- Wolf Blood transforms only the drinker, not every player.
- Skill books teach only the reader; Phasmalist summons and class abilities (Ghostwalk, Eldritch Blood, Well of Life,
  Fire Arrows) act only on their user.
- Talent tomes and memory point books affect only whoever read them, and opening the class menu no longer pulls the
  other player into the meditation realm. Quest items (potions, the dreamflower) stay shared, like the quests.

- Abilities and items act only on their user: Flashpowder, Ghostwalk, the Drifter and Druid affinities and Mesmerize
  no longer affect the other player; MQ11's butterflies only for whoever used them. Ryneus' teddy is gone for everyone
  once someone takes it (only they get it), and NQ03's master skull pays everyone once and disappears for everyone.

**Main menu**
- Enderal's own main menu background instead of Skyrim Together's logo. For this, Enderal AllTogether has to load
  after Skyrim Together in your mod manager (it replaces `meshes/interface/logo/logo.nif`).

**Healing other players** (`EnderalAllTogether.esp`, a light plugin that uses no load order slot)
- Second Breath (all ranks) and the Staff of Healing are channeled golden beams, like Lightning (Second Breath:
  Calia's golden light beam; Staff of Healing: Vampiric Drain's life drain stream painted gold), instead of a charged invisible hit. You see the beam connect with the player you're
  healing, it plays on every player's game so the heal reliably lands, and it sounds like Restoration's own channeled
  healing (no more punch sound on every hit).
- A small golden flash shows where the beam lands, on people too; sweeping the beam leaves a short fading trail.
- Same heal per second as vanilla: one second of beam heals, costs and adds arcane fever like one old cast (which took
  about a second: half a second of charge plus the release). Rank I: 25 Health for 24 magicka per second. Light Magic
  perks apply as before. The NPC versions and Elixir are unchanged.
- Arcane fever builds up every second while the beam heals, and you get one message with the total when you let go,
  like Enderal's own Boon.
- Arcane fever at 100 no longer kills you (in co-op you respawn, and Enderal then stopped tracking the fever, which
  kept climbing past 100). Instead you get Overwhelming Arcane Fever: the screen turns red, your Magicka and Stamina
  are gone and your attacks deal no damage. It goes away as soon as your fever drops below 100, and the fever can't climb past 100.
- Enable `EnderalAllTogether.esp` in your plugin list, after `Enderal - Forgotten Stories.esm`. Every player needs it.
- The plugin is generated from Enderal's own records by `tools/make_esp.py`; the names it changes are in English.

**Slowing time** (also `EnderalAllTogether.esp`)
- Slowing time on one game only throws co-op out of sync, so abilities don't do it any more: the target selection of
  Eldritch Blood, Ghostwalk and Skyfall (you pick in real time) and the Theriantrophist transformation keep everything
  else they do. Story slowdowns (visions, memories, quest scenes) stay.
- Fast Reflexes and Steadfast (Keeper) slowed time; instead they now give 2 seconds of half damage and no stagger, at
  the same moments (blocking a power attack; hit below 15 percent Health).
- Eye of the Storm still slows time, on every player's game at once: when one player uses it, everyone's game slows
  down and speeds up again together.

**Tavern games** (Battle of Treomar, Morala's Dice)
- One player plays; while their game runs, the gambling tables are locked for the rest of the party.
- The others are asked whether to watch. Watching puts you in the same seat with controls off: you see the same cards
  and dice land on the table, and you're brought back when the game ends. Each game hides the other player's character
  in the seat meanwhile, so you don't push each other out of it. Whether you watch or not, every bet, throw and result
  shows as a notification.

**Skyrim Together's quest patches**
- Ships an empty `SkyrimTogetherQuestPatches.esp` that replaces Skyrim Together's. The original patches Skyrim's
  Companions scene (C02InductionScene), which doesn't exist in Enderal. Keep the plugin enabled
  (Skyrim Together expects it) and Enderal AllTogether after Skyrim Together, so the empty one wins.

**Scenes and travel**
- When a scene lets go of the player on one game (fade back, controls back, a vision ending), the partner's game does
  too: no more being left blind or frozen. Covers every vision (Penta's house and the main quest) and the MQ03 bench.
- Scenes that place NPCs do it on one game only (Meldor in The Voice from the Water), so they don't freeze in place.
- Story teleports take the party along, at the same moment (the campfire with Esme, the scene with the father in NQR03).
- Myrad travel takes the party along: the partner arrives with you, their game loading the destination at the same
  moment as yours (the plugin moves them right away, no script round trip; in a menu, a conversation or furniture they
  follow as soon as they leave it, within 30 seconds). The flight itself plays on the
  party leader's game, which runs the Myrad; other players go straight to the destination. When the leader lands,
  the others' games end the flight animation on their copy of the leader too (it used to keep flying off).
- The signposts in Ark take the party along, like Myrad travel, wherever the partner is: when the destination marker
  isn't loaded on their game (another cell or an interior), they go to its cell and position instead.
- Unstuck key (End, set in `SKSE/Plugins/EnderalAllTogether.ini`): if any scene still leaves you stuck, press it. It also
  ends music a broken sequence left playing (combat music that never stops), which otherwise survives reloading.
  Pressed in a fight with guards over a bounty, it surrenders for you: the bounty is paid if you can afford it and
  the guards stand down, for when they won't talk to you (stolen items stay with you).
  It also clears a leftover vision slowdown, invisibility or ghost mode, fades the game back in when a fade got stuck
  (Skyrim Together's death fade), puts other players stuck in an animation on
  your game back to normal, and only works in gameplay (not in menus or chat).
- Books and notes wait until you close them, as in vanilla: no ambushes, scenes or dialogue starting while you read
  (Yero's journal, the Butcher of Ark note and 30 more). Voiced letters still narrate while you read.
- House furniture is shared: whoever buys it, it appears in everyone's house.
- Taming the Waves: a burning stone fragment one player saves is saved for everyone, so the counters agree and no
  game destroys a stone someone else saved; its combat music ends for everyone.
- NQ22's diary pages count once: a page someone else picks up only disappears for you (it used to count twice
  and hand you a copy).
- Magical and Mystical Symbols: when one player takes a symbol, it's gone for the whole party (no more reloading
  so the other player can take it too), and every player gets the message and the experience for it, even in
  another cell. The count is shared.
- Bounty boards: a bounty one player takes shows up in everyone's journal, with the same objectives, and every
  board agrees on which bounty the party is on.
- Arveldhiin the Wanderer's werewolf phase: his animations no longer break, and he turns into a werewolf on every
  player's game at the same moment (or as soon as a player who wasn't near him comes close). Killing him in that
  phase kills him on every game (no more corpse running around).
- Smoking a pipe no longer runs the smoking script on the other player's copy as well (it animates from their own game).
- Eldritch Blood works on every enemy: Skyrim Together runs each NPC's AI on one player's game, and the victim now turns
  on that game too (its explosion still happens once), also when that player arrives later, for the time it has left. Eldritch Blood and Ghostwalk never mark your partner.
- Kill moves stay off in a party. Skyrim Together turns them off when it connects, but loading a save in a party
  brought them back (the setting is saved with the game), and a kill move breaks the other players' copies of both actors.
- Icecaps: each one eaten raises everyone's carry weight by 1, once (two players eating at the same moment both
  count; a reload never counts one twice). Mining next to a partner no longer spams errors.
- Everyone rides their own mount: in co-op the horse flute brings your personal Whirlwind, horse or Father's Shadow,
  and the others see it too. Before, each mount existed once and the flute pulled it away from whoever had it.
- Talking paintings and statues are heard by everyone: their lines (Rys in A Touching Effigy) play with voice and
  subtitle on every player's game, not only for the player talking to them.
- The bank account is personal and safe: Skyrim Together could replace the vault box's gold with another player's
  copy (a whole deposit vanished). Your balance is kept in your own save and restored before the bank uses it.
- Puzzles and lifts work for both players: the temple pillars rise for the whole party, and dungeon lifts end up in
  the same position for everyone, whoever pulls the lever, also for a partner who arrives later (only the rider's
  controls are locked).

**Sync plugin** (128 of Enderal's global variables)
- Relationships: the party makes its choices together and the leader picks them. Companions' sympathy and flirts
  aren't synced, but everyone sees the "approves / dislikes" message. If a member talks to a companion alone, or
  leadership moves to the other save, the values can differ: accepted.
- Quest objectives: every objective shown, completed or failed in one player's journal appears in everyone's, whatever
  script set it (Skyrim Together only shares quest stages). Personal system quests like arcane fever stay personal.
- Quest counters: artifacts, black stones, clues, pages and more count for the whole party, so collection quests
  don't get stuck when the items are split between players.
- Story choices and world state: sides taken, people spared, wishing wells, the shared house, horses and mule.

Not synced on purpose: personal progress (levels, talent points, learning points), achievements, abilities,
runtime switches and puzzles in progress. The full sorted list with reasons is in the source (`src/SyncList.h`).

## How the sync works
- Counters share the *difference* ("+1 page"), so both players' finds count and nothing is counted twice; boss-kill
  counters keep the higher value, since a boss death can count on both machines.
- Story flags share the new value.
- The reference is the Skyrim Together party leader (on builds that report it, otherwise the lowest player ID). It
  brings joining players up to date and sends a check-up every 30 seconds, so a lost message can't leave the games
  different for long. A game that loads a save in a party, or becomes the leader, asks the others for their state
  before sending its own.
- Newest change wins: every value carries when it last changed (kept in the save), and a check-up never undoes a newer
  change, whoever leads. A game with an older value gets the newer one back. So a reconnect that moves leadership to
  a player with an older save can't roll the party back. Every overwrite is logged with the old and new value.
- Messages go through Skyrim Together's plugin API to party members only. The plugin checks for changes and sends up
  to 60 times a second; one send packs as many messages as fit in 256 bytes, and it keeps to 12 sends per second
  (burst 20), below the server's limit of 20 per second shared with other plugins, which drops whatever goes over.
  A change usually reaches the others within a few frames plus the network round trip.

## Source layout
| Path | What it does |
|---|---|
| `src/Net` | messages to and from the party through Skyrim Together |
| `src/SyncList.h` | which globals are shared, and how |
| `src/GlobalSync` | relationships, counters and story choices |
| `src/SharedValues` | small shared values for patched scripts (house furniture), kept in the save |
| `src/ObjectiveSync` | quest objectives for the whole party |
| `src/Party` | scenes and travel: designated player, shared releases and Myrad trips, unstuck, shared Eye of the Storm, Eldritch Blood |
| `src/Vision` | vision starts and ends in one frame (batched actor changes) |
| `src/Work` | main-thread queue for state changes that fast natives ask for |
| `src/Keys` | the unstuck key and the EATBench debug key |
| `src/Papyrus.h` | calling the mod's Papyrus functions from the plugin |
| `src/Voice` | lines of talking activators (paintings, statues) for the whole party |
| `src/SkyrimTogether.h` | our declaration of the Skyrim Together plugin API |
| `mod/` | the script fixes (compiled `.pex` and patched sources) and the plugins |
| `tools/make_esp.py` | builds `mod/EnderalAllTogether.esp` (healing beams) from Enderal's plugins |
| `tools/bsa_extract.py`, `tools/pex_stubs.py` | Enderal's compiled scripts as declaration stubs, for compiling the patched scripts |
| `tools/BENCH.md` | the EATBench benchmark (one debug key, F8) |
| `tools/make_beam_nif.py` | builds the healing beam's model (`mod/meshes/EnderalAllTogether/HealBeam.nif`) from Skyrim's meshes |

Pushes build on GitHub Actions; the artifact is the complete mod (plugin and scripts). Pushing a `v*` tag publishes a release.

## License
MIT for the plugin and the script additions, see [LICENSE](LICENSE). Enderal's scripts belong to SureAI.

## Credits
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)
- [Skyrim Together](https://github.com/tiltedphoques/TiltedEvolution) and absol89's API-Together fork, for the plugin API
- SureAI, for Enderal
