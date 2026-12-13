#!/usr/bin/env python3
"""Lists the arguments of every call to a function across compiled .pex scripts. A .pex has no default parameter
values, but each call site has them filled in: the trailing values most calls agree on are the defaults. Method calls
can't be told apart by script (the object's type isn't in the instruction): pick a distinctive name.

    python3 -I tools/pex_calls.py <dir with .pex> <function name> [<script name>]
"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_stubs  # noqa: E402


def calls(data, target):
    r = pex_stubs.Reader(data)
    r.take("I"); r.take("BBHQ")
    for _ in range(3):
        r.wstring()
    strings = [r.wstring() for _ in range(r.take("H"))]
    s = lambda: strings[r.take("H")]
    if r.take("B"):
        r.take("Q")
        for _ in range(r.take("H")):
            r.take("HHHB")
            n = r.take("H")
            r.p += 2 * n
    for _ in range(r.take("H")):
        r.take("HB")

    def var():
        t = r.take("B")
        if t == 1:
            return "@" + strings[r.take("H")]
        if t == 2:
            return '"' + strings[r.take("H")] + '"'
        if t == 3:
            return str(r.take("i"))
        if t == 4:
            return repr(round(r.take("f"), 6))
        if t == 5:
            return "True" if r.take("B") else "False"
        return "None"

    out = []

    def function():
        s(); r.take("H"); r.take("I"); r.take("B")
        for _ in range(r.take("H")):
            r.take("HH")
        for _ in range(r.take("H")):
            r.take("HH")
        for _ in range(r.take("H")):
            op = r.take("B")
            fixed = [var() for _ in range(pex_stubs.FIXED_ARGS[op])]
            extra = []
            if op in pex_stubs.VARARGS:
                n = int(var())
                extra = [var() for _ in range(n)]
            if op == 23 and fixed[0].lower() == "@" + target.lower():  # callmethod name, self, result
                out.append((None, extra))
            elif op == 25 and fixed[1].lower() == "@" + target.lower():  # callstatic class, name, result
                out.append((fixed[0][1:].lower(), extra))
            elif op == 24 and fixed[0].lower() == "@" + target.lower():  # callparent name, result
                out.append((None, extra))

    for _ in range(r.take("H")):
        s(); r.take("I"); s(); r.take("H"); r.take("I"); r.take("H")
        for _ in range(r.take("H")):
            r.take("HHI"); var()
        for _ in range(r.take("H")):
            s(); s(); r.take("H"); r.take("I")
            f = r.take("B")
            if f & 4:
                r.take("H")
            else:
                if f & 1:
                    function()
                if f & 2:
                    function()
        for _ in range(r.take("H")):
            s()
            for _ in range(r.take("H")):
                s(); function()
    return out


def main():
    src, fn = sys.argv[1], sys.argv[2]
    script = sys.argv[3].lower() if len(sys.argv) > 3 else None
    seen = collections.Counter()
    for f in sorted(os.listdir(src)):
        if not f.endswith(".pex"):
            continue
        try:
            found = calls(open(os.path.join(src, f), "rb").read(), fn)
        except Exception as e:  # noqa: BLE001
            print(f"{f}: {e}", file=sys.stderr)
            continue
        for obj, args in found:
            if script and obj is not None and obj != script:
                continue  # a global function of another script
            seen[(len(args), tuple(a if not a.startswith("@") else "<var>" for a in args))] += 1
    for (n, args), c in seen.most_common(25):
        print(c, n, ", ".join(args))


if __name__ == "__main__":
    main()
