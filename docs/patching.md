# Patching an Enderal script for co-op

How the overrides in `mod/Source/Scripts` are written, so the next one looks like the others.

## Start from Enderal's source

Copy the script from Enderal's own sources (git.eddoursul.win/enderal/enderalse, `source/scripts/<name in lower
case>.psc`), not from a disassembly, and change as little as possible. Keep every property, variable and state as it
is: the plugin's records fill the properties and saves store the variables. New variables are fine; renamed or removed
ones lose their saved value. Files stay CRLF.

## What Skyrim Together does to a script

- Quest stages run on every game (each runs the stage fragment).
- Scenes run on every game, each at its own pace.
- An NPC's AI runs on one game (the owner); a copy dies when the owner's health hits 0, even in essential bleedout.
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
(`tools/pex_dis.py` shows it), and check that the declarations still match the shipped script.
