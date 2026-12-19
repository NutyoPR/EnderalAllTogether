#!/usr/bin/env python3
"""Writes declaration-only .psc stubs from compiled Skyrim .pex scripts, for compiling against scripts whose sources
aren't available (tools/build_scripts.sh imports these, not the .pex: see there why). Extract the .pex files first with
tools/bsa_extract.py.

    python3 -I tools/pex_stubs.py <dir with .pex> <out dir>

A .pex has no default parameter values: stubs declare every parameter as required. Where a script leaves arguments
out, the compiler says so; add the real default to that stub by hand (see the call's other uses in Enderal's code).
"""
import os
import struct
import sys

# opcode -> number of fixed arguments; the call opcodes add a counted list of variable arguments.
FIXED_ARGS = {
    0: 0, 1: 3, 2: 3, 3: 3, 4: 3, 5: 3, 6: 3, 7: 3, 8: 3, 9: 3, 10: 2, 11: 2, 12: 2, 13: 2, 14: 2, 15: 3, 16: 3, 17: 3,
    18: 3, 19: 3, 20: 1, 21: 2, 22: 2, 23: 3, 24: 2, 25: 3, 26: 1, 27: 3, 28: 3, 29: 3, 30: 2, 31: 2, 32: 3, 33: 3,
    34: 4, 35: 4,
}
VARARGS = {23, 24, 25}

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

    for _k, _v in json.load(open(_extra)).items():
        DEFAULTS.setdefault(_k, {}).update(_v)

BUILTIN = {"getstate", "gotostate", "onbeginstate", "onendstate"}


class Reader:
    def __init__(self, data):
        self.d, self.p = data, 0

    def take(self, fmt):
        v = struct.unpack_from(">" + fmt, self.d, self.p)
        self.p += struct.calcsize(">" + fmt)
        return v if len(v) > 1 else v[0]

    def wstring(self):
        n = self.take("H")
        s = self.d[self.p:self.p + n].decode("cp1252")
        self.p += n
        return s


def read_header(r):
    """Reads a .pex header up to the objects: returns the string table and the user flags (bit index -> name)."""
    if r.take("I") != 0xFA57C0DE:
        raise ValueError("not a pex")
    r.take("BBHQ")
    for _ in range(3):
        r.wstring()
    strings = [r.wstring() for _ in range(r.take("H"))]
    if r.take("B"):  # debug info
        r.take("Q")
        for _ in range(r.take("H")):
            r.take("HHHB")
            lines = r.take("H")
            r.p += 2 * lines
    user_flags = {}
    for _ in range(r.take("H")):
        name = strings[r.take("H")]
        user_flags[r.take("B")] = name
    return strings, user_flags


def parse(data):
    r = Reader(data)
    strings, user_flags = read_header(r)
    s = lambda: strings[r.take("H")]

    def vardata():
        t = r.take("B")
        if t in (1, 2):
            r.take("H")
        elif t in (3, 4):
            r.take("I")
        elif t == 5:
            r.take("B")
        return t, None

    def int_vardata():
        t = r.take("B")
        if t != 3:
            raise ValueError("vararg count is not an int")
        return r.take("i")

    def function():
        ret = s()
        r.take("H")  # doc
        r.take("I")  # user flags
        flags = r.take("B")
        params = [(s(), s()) for _ in range(r.take("H"))]
        for _ in range(r.take("H")):
            r.take("HH")
        for _ in range(r.take("H")):
            op = r.take("B")
            for _ in range(FIXED_ARGS[op]):
                vardata()
            if op in VARARGS:
                for _ in range(int_vardata()):
                    vardata()
        return ret, flags, params

    objects = []
    for _ in range(r.take("H")):
        name = s()
        r.take("I")
        parent = s()
        r.take("H")
        flags = r.take("I")
        r.take("H")
        for _ in range(r.take("H")):
            r.take("HHI")
            vardata()
        props = []
        for _ in range(r.take("H")):
            pname, ptype = s(), s()
            r.take("H")
            r.take("I")
            pflags = r.take("B")
            if pflags & 4:
                r.take("H")
            else:
                if pflags & 1:
                    function()
                if pflags & 2:
                    function()
            props.append((pname, ptype))
        funcs = []
        for _ in range(r.take("H")):
            state = s()
            for _ in range(r.take("H")):
                fname = s()
                ret, fflags, params = function()
                if state == "":
                    funcs.append((fname, ret, fflags, params))
        objects.append((name, parent, flags, user_flags, props, funcs))
    return objects


def stub(obj):
    name, parent, flags, user_flags, props, funcs = obj
    words = [f"Scriptname {name}"]
    if parent:
        words.append(f"extends {parent}")
    for bit, flag in sorted(user_flags.items()):
        if flags & (1 << bit) and flag.lower() in ("hidden", "conditional"):
            words.append(flag.capitalize())
    lines = [" ".join(words)]
    for pname, ptype in props:
        lines.append(f"{ptype} Property {pname} Auto")
    for fname, ret, fflags, params in funcs:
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
                objects = parse(f.read())
        except Exception as e:  # noqa: BLE001 - report and go on
            failed += 1
            print(f"{fn}: {e}", file=sys.stderr)
            continue
        for obj in objects:
            with open(os.path.join(out, obj[0] + ".psc"), "w", encoding="cp1252") as f:
                f.write(stub(obj))
            n += 1
    print(f"{n} stub(s), {failed} failed", file=sys.stderr)


if __name__ == "__main__":
    main()
