#!/usr/bin/env python3
"""Writes declaration-only .psc stubs from compiled Skyrim .pex scripts, for compiling against scripts whose sources
aren't available (tools/build_scripts.sh imports these, not the .pex: see there why). Extract the .pex files first with
tools/bsa_extract.py.

    python3 -I tools/pex_stubs.py <dir with .pex> <out dir>

A .pex has no default parameter values: stubs declare every parameter as required. Where a script leaves arguments
out, the compiler says so; add the real default to that stub by hand (see the call's other uses in Enderal's code).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_dis  # noqa: E402

# Default values of vanilla functions whose sources SKSE doesn't ship (script.function -> parameter -> default).
# Extend it when the compiler reports "Not enough arguments provided" for a call to a stubbed script.
DEFAULTS = {
    "debug.trace": {"aiSeverity": "0"},
    "debug.traceandbox": {"aiSeverity": "0"},
    "debug.tracestack": {"asTextToPrint": '"Tracing stack on request"', "aiSeverity": "0"},
    "debug.traceuser": {"aiSeverity": "0"},
    "message.show": {f"afArg{i}": "0.0" for i in range(1, 10)},
    "message.showashelpmessage": {"asContext": '""'},
    "imagespacemodifier.apply": {"afStrength": "1.0"},
    "imagespacemodifier.applycrossfade": {"afFadeDuration": "1.0"},
    "imagespacemodifier.popto": {"afStrength": "1.0"},
    "imagespacemodifier.removecrossfade": {"afFadeDuration": "1.0"},
    "visualeffect.play": {"afTime": "-1.0", "akFacingObject": "None"},
    "effectshader.play": {"afDuration": "-1.0"},
    # UIExtensions
    "uiextensions.getmenu": {"reset": "False"},
    "uiextensions.openmenu": {"akForm": "None", "akReceiver": "None"},
    "uilistmenu.openmenu": {"aForm": "None", "aReceiver": "None"},
    "uimenubase.openmenu": {"akForm": "None", "akReceiver": "None"},
    # Enderal's own (recovered from its call sites with tools/pex_calls.py)
    "_00e_helpmessage.show": {"afInterval": "1.0", "aiMaxTimes": "1"},
    "_00e_func_setnpcascompanion.setnpcascompanion": {"iCompanionHealth": "100", "iCompanionStamina": "100", "iCompanionMagicka": "100"},
    "_00e_timecontrol.skiptimetohour": {"fMinHoursToSkip": "0.0"},
    "_00e_equipcontrol.sheatheweapon": {"bWaitForAnimation": "True"},
    "_00e_func_waitforref.waitforreferencetoload": {"iFramesToWait": "180"},
    "_fs_phasmalist_controlquest.teleportapparitiontoplayer": {"bSilent": "False"},
    "_00e_func_computeneededexp.run": {"fExpAcc": "1.0", "fExpAcc_Level20": "1.2", "fExpAcc_Level30": "1.5", "fExpAcc_Level40": "2.0"},
}
# More defaults, recovered from Enderal's call sites (tools/pex_calls.py).
_extra = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pex_defaults.json")
if os.path.exists(_extra):
    import json

    with open(_extra) as _f:
        _loaded = json.load(_f)
    for _k, _v in _loaded.items():
        DEFAULTS.setdefault(_k, {}).update(_v)

BUILTIN = {"getstate", "gotostate", "onbeginstate", "onendstate"}


def stub(script):
    name = script.name
    words = [f"Scriptname {name}"]
    if script.parent:
        words.append(f"extends {script.parent}")
    for bit, flag in sorted(script.user_flags.items()):
        if script.flags & (1 << bit) and flag.lower() in ("hidden", "conditional"):
            words.append(flag.capitalize())
    lines = [" ".join(words)]
    for pname, ptype in script.property_list:
        lines.append(f"{ptype} Property {pname} Auto")
    for f in script.all_functions:
        if f.state != "" or "." in f.name:  # other states and property accessors aren't declared
            continue
        fname, ret, fflags, params = f.name, f.returns, f.flags, f.params
        if fname.lower() in BUILTIN:
            continue
        defaults = DEFAULTS.get(f"{name}.{fname}".lower(), {})
        # Only a trailing run of parameters can have defaults.
        args, optional = [], True
        for pname, ptype in reversed(params):
            optional = optional and pname in defaults
            args.insert(0, f"{ptype} {pname}" + (f" = {defaults[pname]}" if optional else ""))
        if fname.lower().startswith("on") and ret.lower() == "none" and not fflags & 1:
            lines.append(f"Event {fname}({', '.join(f'{t} {n}' for n, t in params)})")
            lines.append("EndEvent")
            continue
        head = f"Function {fname}({', '.join(args)})"
        if ret.lower() != "none":
            head = f"{ret} {head}"
        if fflags & 1:
            head += " Global"
        head += " Native"
        lines.append(head)
    return "\n".join(lines) + "\n"


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    n = failed = 0
    for fn in sorted(os.listdir(src)):
        if not fn.lower().endswith(".pex"):
            continue
        try:
            with open(os.path.join(src, fn), "rb") as f:
                objects = pex_dis.parse(f.read())
        except Exception as e:  # noqa: BLE001 - report and go on
            failed += 1
            print(f"{fn}: {e}", file=sys.stderr)
            continue
        for obj in objects:
            with open(os.path.join(out, obj.name + ".psc"), "w", encoding="cp1252") as f:
                f.write(stub(obj))
            n += 1
    print(f"{n} stub(s), {failed} failed", file=sys.stderr)


if __name__ == "__main__":
    main()
