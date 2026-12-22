# Patching an Enderal script for co-op

How the overrides in `mod/Source/Scripts` are written, so the next one looks like the others.

## Start from Enderal's source

Copy the script from Enderal's own sources (git.eddoursul.win/enderal/enderalse, `source/scripts/<name>.psc`) at the
version in `tools/upstream_ref.txt`, not from a disassembly. Files stay CRLF. Only override a script that needs a
co-op change: every override is one more conflict with other mods and one more file to follow on Enderal updates.

## Changing Enderal's code

Inside a script we already override, Enderal's code can be cleaned up like ours (repeats, dead code), as long as:

1. **What other scripts and saves see stays.** Properties (with their defaults), variables, states, function names,
   parameters (with their defaults), return types, `Global`, and the `Hidden`/`Conditional` flags on the `Scriptname`
   line. Records fill the properties, saves store the variables, and fragments we don't override call the functions.
   New variables are fine; renamed or removed ones lose their saved value.
2. **Solo play stays the same.** A real Enderal bug fix is fine, but in its own commit that says so, never mixed into
   a cleanup.
3. **It's checked.** A change that shouldn't change behavior compiles to the same code; a restructuring (a repeated
   block made a function) is checked in the `tools/pex_dis.py` diff of the functions it touched.

## When Enderal SE updates

`tools/upstream_ref.txt` holds the Enderal SE version our overrides are based on. `python3 -I tools/upstream_check.py
<new version> --diff` lists the overrides Enderal changed since then, with Enderal's diff: carry each into our copy,
then set `upstream_ref.txt` to the new version.

## What Skyrim Together does to a script

- Quest stages run on every game (each runs the stage fragment).
- Scenes run on every game, each at its own pace.
- An NPC's AI runs on one game (the owner); when the owner's health hits 0 a copy dies, or goes
  down if it's essential. Races aren't synced (`npcrace:`).
- Anything spawned with `PlaceActorAtMe` shows on every game.
- A player's magic effects are copied to their character on the other games, and their hits and activations replayed.

## The helpers (EnderalAllTogether.psc)

All of them are safe without the plugin.

| Problem | Use |
| --- | --- |
| An effect, hit or activation that only belongs to one player | `If akTarget != Game.GetPlayer() ; EAT: ...` then `Return` (`akCaster` for replayed hits and powers, `akActionRef` for activations) |
| Something only one game may do: spawn, drop an item, run a boss fight | `If !EnderalAllTogether.RunsHere()` then `Return` |
| An NPC that has to die on every game | `EnderalAllTogether.ShareDeath(akActor)`, plus `ApplySharedDeath(Self, False)` in its `OnLoad` |
| Telling a partner from an NPC | `EnderalAllTogether.IsPartner(akActor)` |
| World state Skyrim Together doesn't sync | `ShareValue` / `GetSharedValue`, handled in `OnShared` with `KeyForm(asKey)` |
| A travel the party should follow | `EnderalAllTogether.ShareTravel(marker)` right before the player's own `MoveTo` |
| A book script under unpaused menus | `EnderalAllTogether.WaitForBookClosed()`, behind the `STR_ReadPending` flag every `OnRead` override has |

Natives (`IsDesignatedPlayer`, `ShareValue`...) need an `IsLoaded()` check first; the helpers do it for you.

## Comments

One line, starting with `EAT:`, saying why the change is there. No dates, test logs or "used to": the commit message
holds the history and the evidence (seen in a log, or read from the scripts).

## Building

`tools/build_scripts.sh` (see its header). It rebuilds every script: keep only the .pex files whose code changed
(`tools/pex_dis.py` shows it), and check that the declarations still match the shipped script (rule 1 above).
