# Enderal AllTogether

Script fixes and a sync plugin for playing Enderal SE in co-op with Skyrim Together.

Skyrim Together syncs players, NPCs and quest stages. Enderal keeps a lot of its story somewhere else (global
variables, quest objectives, scripted scenes), and a good part of its scripts assume there's only one player in the
world. In co-op that means black screens, journals that don't match, books teaching both of you, puzzles that only work
for one player, quests that stop progressing and the occasional softlock. Enderal AllTogether fixes as much of that as
possible, for the most seamless Depression Together experience.

This README has no story spoilers. Quests are referred to by their game ID and name, for example `MQ04` *Taming the
Waves*, so you can look them up in the console (`sqv MQ04`) if something seems off.

## Requirements
- **Enderal SE** 2.1.4 on Skyrim 1.7.104 (the only version tested so far)
- **SKSE64** and **Address Library**
- **Skyrim Together built from absol89's fork.** It provides the plugin API this mod uses to talk to the party.
  On any other Skyrim Together build the sync plugin stays inactive; the script fixes still work.
- **Every player** in the party needs the mod, same version.

## How to play
https://wiki.tiltedphoques.com/tilted-online/general-information/playguide

## Installation
1. Install with your mod manager and let it **load after Skyrim Together**. It replaces Skyrim Together's menu logo,
   its font and its quest patch plugin, so it has to win those conflicts.
2. Enable `EnderalAllTogether.esp` after `Enderal - Forgotten Stories.esm`. It's a light plugin (no load order slot).
3. Keep `SkyrimTogetherQuestPatches.esp` enabled. Skyrim Together expects it, but the original patches a Skyrim scene
   that doesn't exist in Enderal, so this mod ships an empty one to replace it.

## Feature set

### Your character stays yours
- Skill books, talent tomes and memory point books only count for the player who read them.
- Class abilities (Ghostwalk, Eldritch Blood, Well of Life, Fire Arrows), Flashpowder, Mesmerize and the Drifter,
  Druid, Brute and Nightwolf affinities only affect their user, not everyone else in the party.
- Werewolf powers (Howl, Transform Back, Beast Instinct, the portable laboratory) and claw hits only work for the
  werewolf who used them. Your partner turning back no longer turns you back.
- Wolf Blood only transforms whoever drank it. Phasmalist summons only listen to whoever summoned them.
- Meditating no longer pulls the other player into the meditation realm with you.
- Levels, skills, talent points and learning points are never shared. It's co-op, not one character for two people.

### One journal for the whole party
- **Objectives:** every objective shown, completed or failed in one player's journal shows up in everyone's, no matter
  which script set it. Skyrim Together only shares quest stages, which isn't enough for Enderal.
- **Counters:** collection quests (artifacts, black stones, clues, pages and similar) count for the whole party, and
  nothing counts twice when two players pick something up at once.
- **Choices:** story decisions, people spared, sides taken and world state are the same for everyone.
- **Joining:** a player who joins, or loads a save while in the party, gets the leader's state.
- **Companions:** sympathy isn't synced. The leader does the talking, so the leader's save is the one that counts.

### Scenes and travel
- When a cutscene, vision or fade releases the player on one game, it releases everyone. No more black screen or frozen
  controls for whoever wasn't the leader.
- NPCs placed by a scene are placed on one game only, so they don't freeze in place.
- If your copy of a scene runs behind the leader's, it no longer grabs your controls after the leader's game already
  let go, and late elevator or capsule rides don't throw you somewhere after the story moved you on.
- **Conversations:** with Skyrim Together's party dialogue only the leader's game runs the conversation. What a line
  does (characters appearing, visions starting, people walking off) now happens on everyone's game too.
- Story scenes are heard by everyone. If your game skips an NPC's line in a scene, you get the leader's, with voice and
  subtitles.
- **Myrad flights** take the whole party. The flight plays on the leader's game, everyone else's game loads the
  destination at the same time. When the leader lands, the flight animation also ends on everyone else's copy of the
  leader (before, they kept flying off into the distance until they reconnected).
- **The boat to the Isle of Kor** takes the whole party, not just whoever asked the captain.
- **The Ark signposts** and story teleports take the whole party along, wherever the other players are. If the
  destination isn't loaded on their game (another cell or an interior), they're moved to its position directly.
- A player who is in a menu, a conversation, furniture or bleedout follows as soon as they're free (up to 30 seconds).
  Nobody gets pulled out of a scene or meditation.
- Books and notes wait until you close them, like in vanilla. No ambushes, scenes or dialogue starting while you read.

### Combat
- Abilities no longer slow time, because slowing time on one game desyncs everyone. The target selection of Eldritch
  Blood and Skyfall now happens in real time; everything else about them is unchanged.
- Fast Reflexes and Steadfast (Keeper) used to slow time. They now give 2 seconds of half damage and no stagger, at the
  same moments as before (blocking a power attack, getting hit below 15% health).
- Eye of the Storm still slows time, on every player's game at once, and speeds back up for everyone together.
- Eldritch Blood works on every enemy, no matter which player's game runs that enemy. Eldritch Blood never marks
  another player.
- A wild mage leaves one Oorbaya behind, not one per player.
- Kill moves stay off while in a party. They break both actors on the other players' games, and loading a save used to
  turn them back on.

### Healing other players
Requires `EnderalAllTogether.esp`.
- **Second Breath** (all ranks) and the **Staff of Healing** are channeled golden beams, like Lightning, instead of a
  charged, invisible hit. You can see who you're healing, the beam plays on every player's game and the heal reliably
  lands.
- Same heal per second as vanilla: one second of beam heals, costs and adds arcane fever like one old cast. Rank I is
  25 health for 24 magicka per second, Light Magic perks apply as before. NPC versions and Elixir are unchanged.
- Arcane fever builds up while the beam heals, with one message showing the total when you let go.
- **Arcane fever at 100** no longer kills you (in co-op you'd respawn and Enderal would stop tracking the fever). You get
  Overwhelming Arcane Fever instead: red screen, no magicka, no stamina and no damage until the fever drops below 100.

### Quests
| Quest | What changes in co-op |
|---|---|
| `MQ02` *The Void* | The walk to Ark ends when the leader gets there, with Jespar. Before, a partner running ahead froze the leader's controls on the road while Jespar teleported off to the gate without them. |
| `MQ03` *The First Steps* | The bench scene releases every player. |
| `MQ04` *Taming the Waves* | What one player saves is saved for everyone, so no game destroys something another player saved. The combat music ends for everyone. |
| `MQ05` *Part of Something Momentous, Part II* | Each player's gear goes into their own copy of the chest and comes back to them. Before, whoever entered the room first got their gear in everyone's chest. |
| `MQ06` *Part of Something Momentous, Part III* | Your gear is in your own chest. The vision starts for everyone when it starts for the leader, and never starts again after the party already left it (no red screen that won't go away). |
| `MQ10b` *Part of Something Momentous, Part IV* | Lexil's documents are in every player's own chest. |
| `MQ11c` *A Song in the Silence* | The quest item only goes to whoever picked it up and is gone for everyone after. Ketaron's theft only takes the item from the player it happens to, not from everyone. |
| `NQ03` *Bad Vibrations* | The reward pays every player once, then it's gone for everyone. |
| `NQ15` *The Voice from the Water* | Visions release every player, NPCs in its scenes don't freeze. |
| `NQ17` *A Touching Effigy* | Talking paintings and statues are heard by everyone, with voice and subtitles. |
| `NQ22` *Like Newly Born* | Pages count once. A page another player picks up disappears for you instead of being copied. One Ishyian spirit shows up, not one per player. |
| `NQ24` *Home, Sweet Home* | Buy a house, furnish it, it's everyone's house. Furniture bought by anyone shows up for everyone. |
| `NQ29` *Myths and Legends* | The final fight happens on every game at the same moment, animations included, also for players who arrive late. |
| `CQJ02` (Jespar's letter) | One messenger kid comes to the party, not one per player. |
| `FS_NQR01` (the Dust Pit) | The commentator announces each fight once. Hitting or killing a fighter is never a crime. Raga Shadowclaw turns into a werewolf on every game, and her fight and the beast's end for everyone at the same time. |
| `FS_NQ02` *Our Mark on This World* | The story teleport takes the whole party. |
| `FS_NQR03` *In Our Shadows* | The story teleport takes the whole party. |
| `NQ_Bounty01`-`03` *Wanted in Riverville!*, *Ark!*, *Duneville!* | A bounty one player takes is in everyone's journal with the same objectives, and every board agrees on it. |

### Everything else
- **Magical and Mystical Symbols** are taken once for the whole party, and every player gets the message and the
  experience, even in another cell.
- **Puzzles and lifts:** the temple pillars rise for everyone, and dungeon lifts end up in the same position on every
  game no matter who pulls the lever, also for players who show up later.
- **Bank:** your account is personal. Skyrim Together could replace the vault's gold with another player's copy and wipe
  a deposit; your balance is now kept in your own save.
- **Icecaps:** each one eaten gives the whole party +1 carry weight, once.
- **Things only you use:** the Forgotten Stories dismantling bench opens on your screen with your weapons, and pulling
  the riddle chain only takes your controls, not your partner's.
- **Tavern games** (Battle of Treomar, Morala's Dice): one player plays and the tables lock for everyone else. The
  others can watch from the same seat, and every bet, throw and result shows as a notification.
- Sitting down for a smoke doesn't glitch out everyone else anymore. Go green.
- **Brawls:** your partner's fists landing on your opponent no longer count as someone jumping in.
- **Background chatter:** NPC small talk that gets stuck restarting (about 15 times a second, each one sent to the
  party by Skyrim Together) now takes its usual break after ten tries. Untested.
- Enderal's own main menu background instead of the Skyrim Together logo.
- Skyrim Together's menus and name tags use Enderal's font (Dumbledor). It has no Cyrillic and few accented letters
  beyond Western European ones: menus show those in another font, name tags show a `?`.

## Unstuck key
Press **End** (change it in `SKSE/Plugins/EnderalAllTogether.ini`) when something still leaves you stuck. It only works
in gameplay, not in menus or chat. It:
- releases you from a scene that didn't let go (controls, camera, fades)
- fades the screen back in after a stuck fade, including getting up from bleedout early
- clears screen effects a broken sequence left on, like a red tint or a vision that never ended (your Arcane
  Fever screen stays)
- stops music a broken sequence left playing (combat music that survives reloads)
- clears leftover slowdowns, invisibility or ghost mode
- puts other players stuck in an animation on your game back to normal
- surrenders to guards in a bounty fight that won't end: in co-op the bounty is cleared for free (these are mostly
  the mod's fault), without Skyrim Together you pay it, and the guards stand down

This is your best friend btw.

## How the sync works
- Every change is sent to the party the moment it happens: a choice, a counter going up, an objective, a shared value.
- A player who joins, or loads a save while in the party, asks the leader for the party's state and takes it as it is.
  Counters never go down.
- Messages go only to party members through Skyrim Together's plugin API, packed together and kept under the server's
  rate limit. A change usually reaches the others within a few frames plus ping.
- What is and isn't synced, with the reason for each, is listed in `src/SyncList.h`.

## Compatibility
- Mods that change the same Enderal scripts conflict with this one. Load Enderal AllTogether after them; if a quest
  misbehaves in co-op, check whether another mod overrides its scripts.
- Mods that change Second Breath or the Staff of Healing conflict with the healing beams.
- Single player works fine, the mod stays out of the way when you're not in a party.

## Known limitations
- Some issues can only be fixed in Skyrim Together itself, for example NPCs starting a conversation with every player at
  once. We're working on that.
- Playing apart, or switching leaders mid-playthrough, isn't supported. Skyrim Together doesn't support it either.
- Only tested on Skyrim 1.7.104 with Enderal 2.1.4.

## FAQ
**Nothing syncs.**
Open `Documents/My Games/Skyrim Special Edition/SKSE/EnderalAllTogether.log`. If it says *Skyrim Together plugin API
not found* or *doesn't report the party leader*, you're not running a current Skyrim Together build from absol89's
fork.

**The log says a global was "not found, not synced".**
Harmless. That variable doesn't exist in your Enderal version, so there's nothing to sync.

**I'm stuck in a black screen / can't move.**
Press End.

**Something doesn't sync or a quest breaks.**
Report it on GitHub with your logs: `SKSE/EnderalAllTogether.log` and `Logs/Script/Papyrus.0.log` from
`Documents/My Games/Skyrim Special Edition`, from every player if possible. Most of these fixes exist because someone
sent a log.

**Open Papyrus Profiler says "CodeTasklet::Process is not in OpenPapyrus.pdb" on Linux.**
Proton's symbol reader gives up on part of Open Papyrus's PDB (Windows' reader doesn't). Run
`python3 tools/fix_openpapyrus_pdb.py <path to OpenPapyrus.pdb>` with the game closed, again after every Open Papyrus
update. It keeps the original as `OpenPapyrus.pdb.orig`.

## Building
Pushes build on GitHub Actions, and the artifact is the complete mod (plugin and scripts). Pushing a `v*` tag publishes
a release. The tools to compile the patched scripts locally are in `tools/`; how a script patch is written is in
[docs/patching.md](docs/patching.md).

## License
MIT for the plugin and the script changes, see [LICENSE](LICENSE). Enderal's scripts belong to SureAI, so take whatever
helps.

## Credits
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)
- [Skyrim Together](https://github.com/tiltedphoques/TiltedEvolution) and absol89 for the plugin API
- Dumbledor 3 Thin by GeM/FF, resized for Skyrim Together's menus with `tools/make_str_font.py`
- [rzamidor](https://github.com/rzamidor) for co-op playtesting
- SureAI for Enderal
