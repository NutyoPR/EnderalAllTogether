# Enderal AllTogether

script fixes and a sync plugin for playing enderal with skyrim together. enderal assumes there's only one player, so in
co-op stuff breaks: black screens, journals that don't match, books teaching both of you, puzzles only working for one,
quests not progressing properly, and softlocks. this fixes a lot of that, for the most seamless Depression Together
experience.

this is the detailed featurelist. no spoilers, quests are named by their game id and quest name like `MQ04` *Taming the
Waves*, so you can look them up in the console if something's off.

## requirements
- Enderal SE (tested on 2.1.4, skyrim 1.7.104), SKSE, Address Library
- skyrim together from absol89's fork, it has the api this mod talks to. without it the sync part does nothing, the
  script fixes still work
- everyone in the party needs the mod

## install
- load it after skyrim together
- enable `EnderalAllTogether.esp` after `Enderal - Forgotten Stories.esm`, it's a light plugin so no slot used
- keep `SkyrimTogetherQuestPatches.esp` enabled, ours is empty and replaces skyrim together's, theirs patches a skyrim
  scene that doesn't even exist in enderal

## papyrus tweaks ng (optional but get it)
we benched it, scripts run way faster with it. same ini for everyone:

```ini
[VM Tweaks (Tweaks that directly alter the script engine)]
iMaxOpsPerFrame = 1000
iStackDumpTimeoutMS = 15000

[Experimental]
bSpeedUpNativeCalls = true
sScriptClassExclusions = <defaults>
sScriptMethodPrefixesToExclude = <defaults>, Spline, Find, Interrupt, Fast, Make, Replace
```
the extra exclusions keep stuff that changes the world on the main thread, skyrim together hooks those and you don't
want them racing. skyrim 1.7 needs 4.2.1 or newer, keep `bLoadDebugInformation=1` in your game ini.

## what it does

**your build is your build**
- learning books, talent tomes and memory point books only work on whoever read them
- class abilities (Ghostwalk, Eldritch Blood, Well of Life, Fire Arrows), Flashpowder, Mesmerize and the Drifter and
  Druid affinities don't go off on your mates too
- Wolf Blood only transforms whoever drank it, summons only listen to whoever summoned them
- meditating doesn't drag your friend into the meditation realm with you anymore
- levels, skills and talent points are never shared, it's co-op not one shared character

**one journal for the whole party**
- objectives show up for everyone no matter what set them, skyrim together only shares quest stages
- counters (artifacts, black stones, clues, pages) count for the party and nothing counts twice
- your choices stick for everyone
- join mid-game and you get caught up on everything the party did, loading an old save won't roll everyone back
- companions remember what *both* of you did, and everyone sees when they like or hate it. the actual sympathy values
  aren't synced, if you talk to a companion alone they can drift apart, that's fine

**quests**
- `MQ03` *The First Steps*: the bench scene lets go of both of you
- `MQ04` *Taming the Waves*: whatever one player saves is saved for everyone, no game destroying what someone else saved
- `MQ11c` *A Song in the Silence*: the quest item only goes to whoever picked it up, no free copies for the rest of the
  party, and it's gone for everyone after
- `NQ03` *Bad Vibrations*: the reward pays everyone once and then it's gone for everyone
- `NQ15` *The Voice from the Water*: visions let go of both of you, npcs in the scenes don't freeze up
- `NQ17` *A Touching Effigy*: talking paintings and statues are heard by everyone
- `NQ22` *Like Newly Born*: pages count once, no copies
- `NQ24` *Home, Sweet Home*: buy a house, furnish it, it's everyone's house now
- `NQ29` *Myths and Legends*: the big fight happens on everyone's game at the same time, animations included
- `FS_NQ02` *Our Mark on This World*, `FS_NQR03` *In Our Shadows*: story teleports take the whole party
- bounty boards (`NQ_Bounty01`, `02`, `03`): a bounty one of you takes is everyone's, every board agrees on it
- magical and mystical symbols are taken once for the party and everyone gets the xp, no more reloading so your friend
  can grab it too

**scenes and travel**
- cutscenes, visions and fades let go of both of you, no more black screen for whoever wasn't the leader
- myrad flights take the party along, your friend lands with you instead of after
- the ark signposts take the party along too, wherever your friend is
- if your friend is in a menu, talking or sitting they follow once they're free
- books wait till you close them so nothing jumps you mid reading that highwayman's note

**combat**
- abilities don't slow time anymore, slowing one game just desyncs everyone. Fast Reflexes and Steadfast give 2 seconds
  of half damage and no stagger instead
- Eye of the Storm still slows time but on everyone's game at once
- Eldritch Blood works on every enemy, Eldritch Blood and Ghostwalk never mark your friend
- kill moves stay off in a party, they break both actors on the other player's game

**healing**
- Second Breath and the Staff of Healing are golden channeled beams now, you can actually see who you're healing and the
  heal lands on everyone's game. same heal per second as vanilla
- arcane fever at 100 doesn't kill you anymore, you get Overwhelming Arcane Fever instead: red screen, no magicka, no
  stamina, no damage till it drops below 100

**the rest**
- puzzles, lifts and bounty boards work for everyone, even if your friend shows up late
- your bank account is yours, skyrim together could swap the vault gold with your friend's and eat a whole deposit
- every icecap eaten is +1 carry weight for the whole party
- tavern games (Battle of Treomar, Morala's Dice): one plays, the rest can watch from the same seat
- sitting down for a smoke doesn't glitch out evryone anymore, go green.
- enderal's own main menu instead of the skyrim together logo

## End key
if something still breaks, press **End** (change it in `SKSE/Plugins/EnderalAllTogether.ini`). gets you out of busted
scenes, fades the screen back in, kills music that never stops, unsticks your friend from a stuck animation and even
gets you out of a guard fight that won't end < this is your best friend btw.

## worth knowing
- some stuff only skyrim together itself can fix, like npcs starting a convo with everyone at once, we're working on that
- still early, if something breaks or doesn't sync let me know on github, logs help a ton. most of these fixes exist
  because someone sent me a log. logs are in `Documents/My Games/Skyrim Special Edition/SKSE/EnderalAllTogether.log`
- the full list of what syncs and what doesn't is in `src/SyncList.h`

## building
pushes build on github actions, the artifact is the whole mod. a `v*` tag makes a release.

## license and credits
MIT, see [LICENSE](LICENSE). the scripts are sureai's anyway so take whatever helps.
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)
- [Skyrim Together](https://github.com/tiltedphoques/TiltedEvolution) and absol89 for the api
- SureAI for Enderal
