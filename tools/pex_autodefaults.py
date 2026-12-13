#!/usr/bin/env python3
"""Reads Caprica's "Not enough arguments provided" errors, finds the called function in the stubs and recovers its
trailing default values from Enderal's call sites (tools/pex_calls.py), adding them to tools/pex_defaults.json.
Regenerate the stubs afterwards (tools/pex_stubs.py) and compile again.

    python3 -I tools/pex_autodefaults.py <caprica log> <scripts dir> <stubs dir> <dir with .pex>
"""
import collections
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_calls  # noqa: E402

log, scripts, stubs, pexdir = sys.argv[1:5]
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pex_defaults.json")
known = json.load(open(out)) if os.path.exists(out) else {}

names = set()
for line in open(log, errors="replace"):
    m = re.match(r"(\S+\.psc) \((\d+), (\d+):(\d+)\): Error: Not enough arguments provided", line)
    if not m:
        continue
    src = open(os.path.join(scripts, m.group(1)), encoding="cp1252", errors="replace").read().split("\n")[int(m.group(2)) - 1]
    # Caprica's columns count a tab as several: take the names called on that line.
    ident = re.findall(r"([A-Za-z_][A-Za-z0-9_]*)\s*\(", src)
    names.update(i for i in ident if i.lower() not in ("if", "while", "elseif", "return"))

decl = re.compile(r"^(?:\S+\s+)?Function (\w+)\(([^)]*)\)(.*)$", re.I)
pex = {f: open(os.path.join(pexdir, f), "rb").read() for f in os.listdir(pexdir) if f.endswith(".pex")}
for name in sorted(names):
    for f in os.listdir(stubs):
        text = open(os.path.join(stubs, f), encoding="cp1252").read().split("\n")
        script = text[0].split()[1].lower()
        for l in text[1:]:
            m = decl.match(l)
            if not m or m.group(1).lower() != name.lower():
                continue
            params = [p.split()[1] for p in m.group(2).split(",") if p.strip() and "=" not in p]
            is_global = "global" in m.group(3).lower()
            seen = collections.Counter()
            for data in pex.values():
                try:
                    for obj, args in pex_calls.calls(data, name):
                        if (obj is None) != (not is_global) or (is_global and obj != script) or len(args) != len(params):
                            continue
                        seen[tuple(args)] += 1
                except Exception:  # noqa: BLE001
                    pass
            total = sum(seen.values())
            defaults = {}
            for i in range(len(params) - 1, -1, -1):
                values = collections.Counter()
                for args, c in seen.items():
                    values[args[i]] += c
                value, count = values.most_common(1)[0] if values else (None, 0)
                if not value or value.startswith("@") or count < max(1, 0.6 * total):
                    break
                defaults[params[i]] = value.replace("'", '"')
            key = f"{script}.{name.lower()}"
            print(f"{key}: {total} call(s) -> {defaults}")
            if defaults:
                known.setdefault(key, {}).update(defaults)
json.dump(known, open(out, "w"), indent=1, sort_keys=True)
