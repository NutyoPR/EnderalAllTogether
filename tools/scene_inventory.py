#!/usr/bin/env python3
"""Lists what every quest stage and scene fragment does to the player, for finding the cutscenes that break in co-op.

    python3 -I tools/scene_inventory.py <dir with Enderal's .pex> <Skyrim.esm> <out dir> [<quest prefix> ...]

<dir with .pex> is build/scripts/pex/scripts (tools/build_scripts.sh extracts it), <Skyrim.esm> Enderal's. Writes
<out dir>/inventory.md (by quest: each stage and scene fragment and what it does) and <out dir>/effects.tsv (one row
per effect). Quest prefixes (MQ, NQ...) limit the report; without them every quest with player effects is listed.

What it looks for, following calls into other scripts (Enderal's helpers: _00E_Func_AIWalk, _00E_VisionControl,
_00E_FadeToBlackControl and each quest's functions script) up to a few calls deep:
- controls off/on, AI-driven player, HUD cart mode, first-person geometry, camera forced
- screen effects (ImageSpaceModifier Apply/ApplyCrossFade/PopTo and Remove/RemoveCrossFade), FadeOutGame
- the player moved, made transparent or ghost, activation blocked on references
- scenes started or stopped, stages set, Utility.Wait (summed per fragment where the time is a literal)

A lock is something taken away from the player (controls, an image space, activation) and an unlock what gives it
back. The report marks every lock whose unlock is in another fragment ("released by"), and why that matters in co-op:
Skyrim Together sets stages from the leader, but every game runs its own copy of a scene, timed by its own NPCs. A
scene fragment locking what a stage unlocks (or the other way round) can run in the wrong order on the other games,
or never, which leaves the lock on (MQ06: the stage that ends the High One vision ran before the scene that starts it).
"""
import collections
import os
import pathlib
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import esm_fragments  # noqa: E402
import pex_dis  # noqa: E402

MAX_DEPTH = 4
# An animated image space modifier this short ends by itself: a transition, not a lock.
TRANSIENT_SECONDS = 30
PLAYER_NAME = re.compile(r"player", re.I)


class Effect:
    __slots__ = ("kind", "resource", "lock", "detail", "via")

    def __init__(self, kind, resource=None, lock=None, detail="", via=()):
        self.kind, self.resource, self.lock, self.detail, self.via = kind, resource, lock, detail, via

    def text(self):
        via = f" (via {' > '.join(self.via)})" if self.via else ""
        return f"{self.detail}{via}"


class Analyzer:
    def __init__(self, pex_dir):
        self.scripts = {}
        for name in os.listdir(pex_dir):
            if name.lower().endswith(".pex"):
                try:
                    script = pex_dis.load(os.path.join(pex_dir, name))
                except Exception as error:  # a damaged or unusual file shouldn't stop the report
                    print(f"{name}: {error}", file=sys.stderr)
                    continue
                self.scripts[script.name.lower()] = script
        self.memo = {}  # (script, function) -> effects, only for walks that weren't cut short
        self.cut = False  # set when the walk running now stopped at MAX_DEPTH or a call cycle

    def find_function(self, script_name, function_name):
        seen = set()
        name = script_name
        while name and name not in seen:
            seen.add(name)
            script = self.scripts.get(name)
            if not script:
                return None, None
            f = script.functions.get(function_name.lower())
            if f:
                return script, f
            name = (script.parent or "").lower()
        return None, None

    def effects(self, script, function, depth=0, stack=()):
        """What a function does, its calls included. A result cut short (depth, cycle) is used where it was found but not
        remembered: the same function reached from nearer the top must show everything."""
        key = (script.name.lower(), function.name.lower())
        if key in self.memo:
            return self.memo[key]
        if depth > MAX_DEPTH or key in stack:
            self.cut = True
            return []
        outer_cut, self.cut = self.cut, False
        stack = stack + (key,)
        literal = {}   # variable -> literal assigned or cast to it in this function
        player = set()  # variables holding the player
        owning = set()  # variables holding GetOwningQuest()
        out = []

        def lit(v):
            if v.kind == "id":
                return literal.get(v.value.lower())
            return v.value if v.kind in ("int", "float", "bool") else None

        def is_player(v):
            return v.kind == "id" and (v.value.lower() in player or bool(PLAYER_NAME.search(v.value)))

        for op, fixed, extra in function.code:
            if op in ("assign", "cast") and fixed[0].kind == "id":
                target = fixed[0].value.lower()
                source = fixed[1]
                if source.kind == "id" and source.value.lower() in owning:
                    owning.add(target)
                if source.kind in ("int", "float", "bool"):
                    literal[target] = source.value
                elif source.kind == "id" and source.value.lower() in literal:
                    literal[target] = literal[source.value.lower()]
                if is_player(source):
                    player.add(target)
                continue
            if op == "callstatic":
                cls, name, result = fixed[0].value.lower(), fixed[1].value.lower(), fixed[2]
                if cls == "game" and name == "getplayer" and result.kind == "id":
                    player.add(result.value.lower())
                out += self.static_effect(cls, name, extra, lit)
                target_script, target_function = self.find_function(cls, name)
                if target_function and cls not in ("game", "utility", "debug", "imagespacemodifier"):
                    out += self.nested(target_script, target_function, depth, stack, f"{cls}.{name}")
            elif op == "callmethod":
                name, self_var, result = fixed[0].value.lower(), fixed[1], fixed[2]
                if name == "getowningquest" and result.kind == "id":
                    owning.add(result.value.lower())
                self_type = script.type_of(function, self_var.value) if self_var.kind == "id" else None
                shown = pex_dis.Value("id", "OwningQuest") if self_var.kind == "id" and self_var.value.lower() in owning else self_var
                out += self.method_effect(self_type, name, shown, extra, lit, is_player)
                if self_type:
                    target_script, target_function = self.find_function(self_type, name)
                    if target_function:
                        out += self.nested(target_script, target_function, depth, stack, f"{self_type}.{name}")
        if not self.cut:
            self.memo[key] = out
        self.cut = self.cut or outer_cut
        return out

    def nested(self, script, function, depth, stack, label):
        return [Effect(e.kind, e.resource, e.lock, e.detail, (label,) + e.via) for e in self.effects(script, function, depth + 1, stack)]

    @staticmethod
    def static_effect(cls, name, args, lit):
        a = [lit(x) for x in args]
        if cls == "game":
            if name == "disableplayercontrols":
                activate = len(a) > 6 and a[6] is True
                out = [Effect("controls", "controls", True, "controls off" + (", activation too" if activate else ""))]
                if activate:
                    out.append(Effect("controls", "activate", True, "activation off"))
                return out
            if name == "enableplayercontrols":
                return [Effect("controls", "controls", False, "controls on"), Effect("controls", "activate", False, "activation on")]
            if name == "setplayeraidriven":
                on = a[0] if a else None
                return [Effect("controls", "ai-driven", on is not False, f"player AI-driven {on}")]
            if name == "sethudcartmode":
                on = a[0] if a else None
                return [Effect("controls", "hud", on is not False, f"HUD cart mode {on}")]
            if name in ("forcefirstperson", "forcethirdperson"):
                return [Effect("camera", None, None, name)]
            if name == "showfirstpersongeometry":
                on = a[0] if a else None
                return [Effect("camera", "fp-geometry", on is False, f"first-person geometry {on}")]
            if name == "fadeoutgame":
                out_ = a[0] if a else None
                return [Effect("fade", "fadeoutgame", out_ is not False, f"FadeOutGame {'out' if out_ else 'in'}")]
            if name in ("enablefasttravel",):
                on = a[0] if a else None
                return [Effect("controls", "fasttravel", on is False, f"fast travel {on}")]
        if cls == "utility" and name in ("wait", "waitmenumode"):
            seconds = a[0] if a and isinstance(a[0], (int, float)) else None
            return [Effect("wait", None, None, f"wait {seconds if seconds is not None else '?'} s")]
        if cls == "imagespacemodifier" and name == "removecrossfade":
            return [Effect("imod", "crossfade", False, "RemoveCrossFade")]
        return []

    @staticmethod
    def method_effect(self_type, name, self_var, args, lit, is_player):
        who = self_var.value if self_var.kind == "id" else "?"
        short = re.sub(r"^::|_var$", "", who)
        if self_type == "imagespacemodifier":
            if name in ("apply", "applycrossfade"):
                resource = "crossfade" if name == "applycrossfade" else f"imod:{short}"
                return [Effect("imod", resource, True, f"{short}.{name}")]
            if name == "popto":
                target = re.sub(r"^::|_var$", "", args[0].value) if args and args[0].kind == "id" else "?"
                return [Effect("imod", f"imod:{short}", False, f"{short}.PopTo({target})"),
                        Effect("imod", f"imod:{target}", True, f"{target} via PopTo")]
            if name == "remove":
                return [Effect("imod", f"imod:{short}", False, f"{short}.Remove")]
        if self_type == "scene" and name in ("start", "forcestart", "stop"):
            return [Effect("scene", None, None, f"{short}.{name}")]
        if name in ("setstage", "setcurrentstageid") and args:
            stage = lit(args[0])
            return [Effect("stage", None, None, f"{'self' if who.lower() == 'self' else short}.SetStage({stage})")]
        if name in ("moveto", "movetoref") and is_player(self_var):
            return [Effect("teleport", None, None, f"player.{name}")]
        if name == "setalpha" and is_player(self_var):
            alpha = lit(args[0]) if args else None
            return [Effect("player", "alpha", alpha not in (1, 1.0), f"player alpha {alpha}")]
        if name == "setghost" and is_player(self_var):
            on = lit(args[0]) if args else None
            return [Effect("player", "ghost", on is not False, f"player ghost {on}")]
        if name == "blockactivation":
            on = lit(args[0]) if args else True
            return [Effect("activation", f"block:{short}", on is not False, f"{short}.BlockActivation({on})")]
        return []


def main():
    pex_dir, esm, out_dir = sys.argv[1:4]
    prefixes = [p.lower() for p in sys.argv[4:]]
    analyzer = Analyzer(pex_dir)
    fragments = esm_fragments.fragments(esm)
    imods = esm_fragments.image_space_modifiers(esm)

    def settle(effects):
        """Animated screen effects that end by themselves within TRANSIENT_SECONDS are no lock."""
        out = []
        for e in effects:
            if e.kind == "imod" and e.lock is True and e.resource.startswith("imod:"):
                animated, seconds = imods.get(e.resource[5:].lower(), (False, 0.0))
                if animated and seconds <= TRANSIENT_SECONDS:
                    e = Effect("imod", None, None, f"{e.detail}, ends by itself after {seconds:g} s", e.via)
                elif animated:
                    e = Effect(e.kind, e.resource, e.lock, f"{e.detail}, plays {seconds:g} s", e.via)
            out.append(e)
        return out

    quest_names = {form_id: editor_id for kind, form_id, editor_id, *_ in fragments if kind == "QUST"}

    # quest form ID -> [(order key, where, script, function, effects)]
    by_quest = collections.defaultdict(list)
    for kind, form_id, editor_id, parent, where, script_name, function_name in fragments:
        quest = form_id if kind == "QUST" else parent
        quest_name = quest_names.get(quest, f"{quest:08X}")
        if prefixes and not any(quest_name.lower().startswith(p) for p in prefixes):
            continue
        script, function = analyzer.find_function(script_name.lower(), function_name)
        if not function:
            continue
        effects = settle(analyzer.effects(script, function))
        if not effects:
            continue
        if kind == "QUST":
            stage = int(where.split()[1])
            label, order = f"stage {stage}", (stage, 0, "")
        elif kind == "INFO":
            topic = f" ({editor_id})" if editor_id else ""
            label, order = f"line {form_id:08X}{topic} {where}", (2 * 10**6, 0, f"{form_id:08X}{where}")
        else:
            label, order = f"scene {editor_id} {where}", (10**6, 0, editor_id + where)
        by_quest[quest].append((order, label, kind, effects))

    os.makedirs(out_dir, exist_ok=True)
    rows = []
    risks = []
    lines = ["# Player effects by quest", "",
             "Generated by tools/scene_inventory.py. **Lock** marks something taken from the player, **unlock** what gives it",
             "back; a lock released only in another fragment lists that fragment. Stage fragments run when Skyrim Together sets",
             "the stage on each game; scene fragments run on each game's own copy of the scene.", ""]
    for quest in sorted(by_quest, key=lambda q: quest_names.get(q, "")):
        entries = sorted(by_quest[quest], key=lambda e: e[0])
        name = quest_names.get(quest, f"{quest:08X}")
        # who releases what: resource -> fragment labels that unlock it
        unlockers = collections.defaultdict(set)
        for _, label, _, effects in entries:
            for e in effects:
                if e.resource and e.lock is False:
                    unlockers[e.resource].add(label)
        lines += [f"## {name} ({quest:08X})", ""]
        for _, label, kind, effects in entries:
            waits = [e for e in effects if e.kind == "wait"]
            total = sum(float(m.group(1)) for e in waits if (m := re.match(r"wait ([\d.]+) s", e.detail)))
            unknown = sum(1 for e in waits if "?" in e.detail)
            wait_text = f", waits {total:g} s" + (f" + {unknown} unknown" if unknown else "") if waits else ""
            lines.append(f"- **{label}**{wait_text}")
            own_unlocks = {e.resource for e in effects if e.resource and e.lock is False}
            for e in effects:
                if e.kind == "wait":
                    continue
                tag = "lock" if e.lock is True else "unlock" if e.lock is False else e.kind
                note = ""
                if e.lock is True and e.resource not in own_unlocks:
                    others = sorted(unlockers.get(e.resource, set()) - {label})
                    note = f" — released by: {', '.join(others)}" if others else " — **never released in this quest**"
                    if others:
                        stage_side = [o for o in others if o.startswith("stage")]
                        local_side = [o for o in others if not o.startswith("stage")]
                        mixed = (kind != "QUST" and stage_side) or (kind == "QUST" and local_side)
                        risks.append((name, label, e.text(), others, bool(mixed)))
                    else:
                        risks.append((name, label, e.text(), [], False))
                lines.append(f"  - {tag}: {e.text()}{note}")
                rows.append("\t".join([name, f"{quest:08X}", label, e.kind, e.resource or "", tag, e.detail, " > ".join(e.via)]))
            for e in waits:
                rows.append("\t".join([name, f"{quest:08X}", label, "wait", "", "wait", e.detail, " > ".join(e.via)]))
        lines.append("")

    summary = ["# Co-op risks", "",
               "Locks released only by another fragment. **stage/scene** marks a lock and its release on different sides: one",
               "follows the leader's stages, the other each game's own scene, so on the other games they can run in the wrong",
               "order (the MQ06 High One vision). **never** marks a lock nothing in the quest releases (another quest, a",
               "script outside fragments, or a real leftover).", ""]
    count = collections.Counter()
    for quest, label, effect, others, mixed in risks:
        count[quest] += 1
    summary.append("| Quest | Cross-fragment locks | stage/scene | never released |")
    summary.append("|---|---|---|---|")
    for quest, n in count.most_common():
        mixed = sum(1 for r in risks if r[0] == quest and r[4])
        never = sum(1 for r in risks if r[0] == quest and not r[3])
        summary.append(f"| {quest} | {n} | {mixed} | {never} |")
    summary += ["", "## stage/scene locks", ""]
    for quest, label, effect, others, mixed in risks:
        if mixed:
            summary.append(f"- {quest}, {label}: {effect} — released by {', '.join(others)}")
    out = pathlib.Path(out_dir)
    (out / "inventory.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    (out / "risks.md").write_text("\n".join(summary) + "\n", encoding="utf-8")
    (out / "effects.tsv").write_text(
        "quest\tquest id\tfragment\tkind\tresource\tlock\tdetail\tvia\n" + "\n".join(rows) + "\n", encoding="utf-8")
    print(f"{len(by_quest)} quests, {len(rows)} effects, {len(risks)} cross-fragment locks: {out_dir}")


if __name__ == "__main__":
    main()
