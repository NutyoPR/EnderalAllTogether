# Enderal AllTogether

*enderal co-op but actually working. fixes + sync for playing Enderal SE with Skyrim Together*

so heres the deal. Skyrim Together syncs players, npcs and quest stages, cool, but enderal keeps a ton of its story in
places ST never looks at, and a bunch of its scripts straight up assume theres only one player in the world. this mod
fixes both. thats it thats the mod.

no spoilers in here, promise. quests are always written as **game id + quest name** like `MQ04` *Taming the Waves*,
so u can find stuff in the console or the creation kit without reading half the plot first.

## what u need
- Enderal SE (tested on 2.1.4, Skyrim 1.7.104), SKSE64, Address Library
- **Skyrim Together from absol89's fork** (the API-Together one), it has the plugin api this mod talks to.
  no fork = the sync plugin just sits there doing nothing (script fixes still work tho)
- evry player needs the mod, not just the host

## Papyrus Tweaks NG (optional but like, do it)
the mod is fast on its own: all the plugin's functions answer straight away on the script thread, and the stuff that
has to happen on the main thread gets batched into one frame. Papyrus Tweaks NG makes enderal's own scripts faster
too. we benched it, it's worth it. same ini on evry player:

```ini
[VM Tweaks (Tweaks that directly alter the script engine)]
iMaxOpsPerFrame = 1000
iStackDumpTimeoutMS = 15000

[Experimental]
bSpeedUpNativeCalls = true
sScriptClassExclusions = <defaults>
sScriptMethodPrefixesToExclude = <defaults>, Spline, Find, Interrupt, Fast, Make, Replace
bBypassCorruptSaveMessage = false
bIgnoreMemoryLimit = false
```
- `bSpeedUpNativeCalls` hits evry script in the game, enderal's included, nothing to rewrite. it only speeds up
  reads tho: anything that changes the world (moving, enabling, adding items...) has to stay on the main thread,
  because Skyrim Together hooks exactly that stuff. thats what the exclusions are for.
- the extras on top of the defaults: `Spline` (SplineTranslateTo), `Find` (FindClosestActor and friends, they walk
  actor lists ST changes), `Interrupt` (InterruptCast), `Fast` (FastTravel), `Make` (MakePlayerFriend), `Replace`
  (SKSE's ReplaceHeadPart). `TranslateTo` is already covered by the default `Translate`.
- `iMaxOpsPerFrame = 1000` is the sweet spot we measured. higher made the world-changing calls slower for us.
- versions: Skyrim 1.7.x needs 4.2.1 or newer (4.1.1 has no 1.7 support), 1.5.97 / 1.6.1170 use 4.1.1. 4.2.1 is
  marked experimental and skips its debug-info hooks on 1.7, so keep `bLoadDebugInformation=1` in the game's ini.

## what it does

### script fixes (158 of enderal's scripts)
- abilities and items only hit whoever used them, not the whole party:
  - Wolf Blood transforms only the one who drank it
  - skill books, talent tomes and memory point books only count for the reader
  - Phasmalist summons and class abilities (Ghostwalk, Eldritch Blood, Well of Life, Fire Arrows) only act on their user
  - Flashpowder, Ghostwalk, the Drifter and Druid affinities and Mesmerize leave ur partner alone
- opening the class menu doesnt yank the other player into the meditation realm anymore lol
- quest items (potions and such) stay shared, same as the quests
- one-time pickups work for the whole party: in `MQ11c` *A Song in the Silence* a quest item is gone for evryone once
  someone takes it (only they get it), and in `NQ03` *Bad Vibrations* the reward pays evryone once and disappears for
  evryone. the butterflies in the `MQ11` quests only react to whoever used them.

### main menu
- enderal's own main menu background instead of ST's logo. for that, Enderal AllTogether has to load **after**
  Skyrim Together in ur mod manager (it replaces `meshes/interface/logo/logo.nif`)

### healing other players (`EnderalAllTogether.esp`, light plugin, no load order slot used)
- Second Breath (all ranks) and the Staff of Healing are now channeled golden beams like Lightning, instead of a
  charged invisible hit. u actually see the beam connect with who ur healing, it plays on evry player's game so the
  heal reliably lands, and it sounds like restoration's own channeled healing (no more punch sound on evry hit, finally)
- a small golden flash shows where the beam lands, and sweeping it leaves a short fading trail
- same heal per second as vanilla: one second of beam heals, costs and adds arcane fever like one old cast did.
  rank I is 25 health for 24 magicka per second. light magic perks work like before, npc versions and Elixir untouched
- arcane fever builds up while the beam heals, and u get one message with the total when u let go
- arcane fever at 100 doesnt kill u anymore (in co-op u respawn, and enderal then stopped tracking the fever, which kept
  climbing past 100, very cursed). now u get Overwhelming Arcane Fever instead: red screen, no magicka, no stamina,
  ur attacks do nothing. goes away the moment the fever drops below 100, and it cant go past 100
- enable `EnderalAllTogether.esp` after `Enderal - Forgotten Stories.esm`. evry player needs it
- the esp is generated from enderal's own records by `tools/make_esp.py`; the names it changes are english

### slowing time (also `EnderalAllTogether.esp`)
- slowing time on one game only = co-op desync, so abilities dont do it anymore. the target picking of Eldritch Blood,
  Ghostwalk and Skyfall (u pick in real time now) and the Theriantrophist transformation keep evrything else they do.
  story slowdowns (visions, memories, quest scenes) stay
- Fast Reflexes and Steadfast (Keeper) used to slow time; now they give 2 seconds of half damage and no stagger, at the
  same moments (blocking a power attack, getting hit below 15% health)
- Eye of the Storm still slows time, but on evry player's game at once: one player uses it, evryones game slows down and
  speeds back up together

### tavern games (Battle of Treomar, Morala's Dice)
- one player plays, and while their game runs the gambling tables are locked for the rest of the party
- the others get asked if they wanna watch. watching puts u in the same seat with controls off, u see the same cards
  and dice land, and u get brought back when its over. each game hides the other player in the seat meanwhile so
  u dont shove each other out of it. watching or not, evry bet, throw and result shows as a notification

### Skyrim Together's quest patches
- ships an empty `SkyrimTogetherQuestPatches.esp` that replaces ST's. the original patches a Skyrim scene that doesnt
  even exist in enderal. keep the plugin enabled (ST expects it) and Enderal AllTogether after ST so the empty one wins

### scenes and travel
- when a scene lets go of the player on one game (fade back, controls back, a vision ending), ur partner's game does
  too. no more being left blind or frozen. covers evry vision (the `NQ15` *The Voice from the Water* ones and the main
  quest ones) and the bench in `MQ03` *The First Steps*
- scenes that place npcs do it on one game only (`NQ15` *The Voice from the Water*), so nobody freezes in place
- story teleports take the party along at the same moment: the campfire in `FS_NQ02` *Our Mark on This World* and the
  teleport scene in `FS_NQR03` *In Our Shadows*
- Myrad travel takes the party along. ur partner arrives with u, their game loads the destination at the same moment
  as urs (the plugin moves them right away, no script round trip). if theyre in a menu, a conversation, furniture or
  bleeding out they follow as soon as theyre free, within 30 seconds. the flight itself plays on the party leader's
  game, evryone else goes straight to the destination. when the leader lands, the others' games end the flight
  animation on their copy of the leader too (it used to just keep flying off into the distance, iconic but no)
- the signposts in Ark work the same way, wherever ur partner is. if the destination isnt loaded on their game
  (another cell, an interior) they go to its cell and position instead
- unstuck key (End, set in `SKSE/Plugins/EnderalAllTogether.ini`): if a scene still leaves u stuck, smash it. it:
  - ends music a broken sequence left playing (combat music that never stops, survives reloads, u know the one)
  - surrenders for u in a fight with guards over a bounty: pays it if u can afford it and the guards stand down, for
    when they wont talk to u (stolen stuff stays with u)
  - clears a leftover vision slowdown, invisibility or ghost mode
  - fades the game back in when a fade got stuck (ST's death fade, or getting up from bleedout early)
  - puts other players stuck in an animation on ur game back to normal
  - only works in gameplay, not in menus or chat
- books and notes wait till u close them, like vanilla: no ambushes, scenes or dialogue starting while ur reading
  (the journal in `MQ02` *The Void*, the notes of `NQ25` *The Butcher of Ark* and 30 more). voiced letters still
  narrate while u read
- house furniture is shared: whoever buys it, it shows up in evryone's house (`NQ24` *Home, Sweet Home*)
- `MQ04` *Taming the Waves*: something one player saves is saved for evryone, so the counters agree and no game destroys
  what someone else saved. its combat music ends for evryone too
- `NQ22` *Like Newly Born*: pages count once. a page someone else picks up just disappears for u (it used to count
  twice and hand u a copy)
- Magical and Mystical Symbols: one player takes a symbol, its gone for the whole party (no more reloading so ur mate
  can grab it too). evry player gets the message and the xp, even in another cell. the count is shared
- bounty boards (`NQ_Bounty01` *Wanted in Riverville!*, `NQ_Bounty02` *Wanted in Ark!*, `NQ_Bounty03` *Wanted in
  Duneville!*): a bounty one player takes shows up in evryones journal with the same objectives, and evry board
  agrees on which bounty the party is on
- `NQ29` *Myths and Legends*: the big fight plays out the same on evry game at the same moment (or as soon as a player
  who wasnt there comes close), with no broken animations, and when its over its over on evry game
- smoking a pipe doesnt run the smoking script on the other player's copy too anymore
- Eldritch Blood works on evry enemy: ST runs each npc's AI on one player's game, and the victim now turns on that game
  too (the explosion still happens once), also when that player shows up later, for the time it has left. Eldritch
  Blood and Ghostwalk never mark ur partner
- kill moves stay off in a party. ST turns them off when it connects, but loading a save brought them back (the setting
  is saved with the game), and a kill move breaks the other players' copies of both actors
- icecaps: each one eaten gives evryone +1 carry weight, once (two players eating at the same moment both count, a
  reload never counts one twice). mining next to ur partner doesnt spam errors anymore
- talking paintings and statues are heard by evryone (`NQ17` *A Touching Effigy*): voice and subtitles on evry
  player's game, not just for whoever's talking to them
- the bank account is personal and safe. ST could swap the vault box's gold with another player's copy (a whole
  deposit just vanished, rip). ur balance lives in ur own save now and gets restored before the bank uses it
- puzzles and lifts work for both: the temple pillars rise for the whole party, and dungeon lifts end up in the same
  position for evryone, whoever pulls the lever, also for a partner who shows up later (only the rider's controls
  get locked)

### sync plugin (126 of enderal's global variables)
- relationships: the party makes its choices together and the leader picks. companion sympathy and flirts arent synced,
  but evryone sees the "approves / dislikes" message. if someone talks to a companion alone, or leadership moves to the
  other save, the values can end up different. accepted, its fine
- quest objectives: evry objective shown, completed or failed in one players journal shows up in evryones, whatever
  script set it (ST only shares quest stages). personal system quests like arcane fever stay personal
- quest counters: artifacts, black stones, clues, pages and more count for the whole party, so collection quests dont
  get stuck when the items are split between players
- story choices and world state: sides taken, people spared, wishing wells, the shared house

not synced on purpose: personal progress (levels, talent points, learning points), achievements, abilities, mounts,
runtime switches and puzzles in progress. the full sorted list with reasons is in `src/SyncList.h`.

## how the sync works (nerd section)
- counters share the *difference* ("+1 page"), so both players' finds count and nothing counts twice. boss-kill
  counters keep the higher value, since a boss death can count on both machines
- story flags share the new value
- the reference is the Skyrim Together party leader (or the lowest player id on builds that dont report a leader). it
  brings joining players up to date and sends a check-up evry 30 seconds, so a lost message cant leave the games
  different for long. a game that loads a save in a party, or becomes leader, asks the others for their state first
- newest change wins: evry value remembers when it last changed (kept in the save), and a check-up never undoes a
  newer change, whoever leads. so a reconnect that moves leadership to someone with an older save cant roll the party
  back. evry overwrite gets logged with the old and new value
- messages go through ST's plugin api to party members only. the plugin checks for changes and sends up to 60 times a
  second, one send packs as many messages as fit in 256 bytes, and it sticks to 12 sends per second (burst 20), under
  the server's limit of 20 per second shared with other plugins (it drops whatever goes over). a change usually
  reaches the others within a few frames plus ping

## source layout
| Path | What it does |
|---|---|
| `src/Net` | messages to and from the party through Skyrim Together |
| `src/SyncList.h` | which globals are shared, and how |
| `src/GlobalSync` | relationships, counters and story choices |
| `src/SharedValues` | small shared values for patched scripts (house furniture), kept in the save |
| `src/ObjectiveSync` | quest objectives for the whole party |
| `src/Party` | scenes and travel: designated player, shared releases and Myrad trips, unstuck, shared Eye of the Storm, Eldritch Blood |
| `src/Vision` | vision starts and ends in one frame (batched actor changes) |
| `src/Work` | main-thread queue for state changes the fast natives ask for |
| `src/Keys` | the unstuck key and the EATBench debug key |
| `src/Papyrus.h` | calling the mod's Papyrus functions from the plugin |
| `src/Voice` | lines of talking paintings and statues for the whole party |
| `src/SkyrimTogether.h` | our declaration of the Skyrim Together plugin api |
| `mod/` | the script fixes (compiled `.pex` and patched sources) and the plugins |
| `tools/make_esp.py` | builds `mod/EnderalAllTogether.esp` (healing beams) from enderal's plugins |
| `tools/bsa_extract.py`, `tools/pex_stubs.py` | enderal's compiled scripts as declaration stubs, for compiling the patched scripts |
| `tools/BENCH.md` | the EATBench benchmark (one debug key, F8) |
| `tools/make_beam_nif.py` | builds the healing beam's model (`mod/meshes/EnderalAllTogether/HealBeam.nif`) from Skyrim's meshes |

pushes build on GitHub Actions, the artifact is the complete mod (plugin + scripts). pushing a `v*` tag publishes a release.

## license
MIT for the plugin and the script additions, see [LICENSE](LICENSE). enderal's scripts belong to SureAI.

## credits
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)
- [Skyrim Together](https://github.com/tiltedphoques/TiltedEvolution) and absol89's fork, for the plugin api
  (the party leader api and party damage scaling from here made it in there, great success)
- SureAI, for making Enderal in the first place
