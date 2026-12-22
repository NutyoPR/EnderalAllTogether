#!/usr/bin/env python3
"""Lists the arguments of every call to a function across compiled .pex scripts. A .pex has no default parameter
values, but each call site has them filled in: the trailing values most calls agree on are the defaults. Method calls
can't be told apart by script (the object's type isn't in the instruction): pick a distinctive name.

    python3 -I tools/pex_calls.py <dir with .pex> <function name> [<script name>]
"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_dis  # noqa: E402


def text(v):
    """An argument as the listing shows it: variables as @name."""
    if v.kind == "id":
        return "@" + v.value
    if v.kind == "float":
        return repr(round(v.value, 6))
    if v.kind == "bool":
        return "True" if v.value else "False"
    return repr(v)


def calls(data, target):
    """(script for a global call or None, [argument text]) for every call to target, in every function."""
    out = []
    name = target.lower()
    for script in pex_dis.parse(data):
        for f in script.all_functions:
            for op, fixed, extra in f.code:
                args = [text(v) for v in extra]
                if op in ("callmethod", "callparent") and fixed[0].kind == "id" and fixed[0].value.lower() == name:
                    out.append((None, args))
                elif op == "callstatic" and fixed[1].kind == "id" and fixed[1].value.lower() == name:
                    out.append((fixed[0].value.lower(), args))
    return out


def main():
    src, fn = sys.argv[1], sys.argv[2]
    script = sys.argv[3].lower() if len(sys.argv) > 3 else None
    seen = collections.Counter()
    for f in sorted(os.listdir(src)):
        if not f.endswith(".pex"):
            continue
        try:
            with open(os.path.join(src, f), "rb") as data:
                found = calls(data.read(), fn)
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
