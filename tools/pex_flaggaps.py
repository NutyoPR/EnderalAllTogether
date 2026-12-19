#!/usr/bin/env python3
"""Fails if a compiled .pex has a gap in its user flag table. A compiler that writes only the user flags a script uses
(Caprica did) gives a script that is Conditional but not Hidden flag 1 with nothing at bit 0. Vanilla doesn't mind;
Open Papyrus before 1.1.1 leaves the gap empty and the game's conditional check (GetVMQuestVariable) aborts on it the
first time it runs. The fix is in the .psc: add Hidden to the Scriptname line, as the Creation Kit's compiler always
writes both.

    python3 -I tools/pex_flaggaps.py <dir with .pex>
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pex_stubs  # noqa: E402


def user_flags(data):
    """Bit index -> flag name, read from the header (before the objects)."""
    return pex_stubs.read_header(pex_stubs.Reader(data))[1]


def main():
    folder = sys.argv[1]
    bad = []
    for name in sorted(os.listdir(folder)):
        if not name.lower().endswith(".pex"):
            continue
        with open(os.path.join(folder, name), "rb") as f:
            flags = user_flags(f.read())
        missing = [bit for bit in range(max(flags, default=-1) + 1) if bit not in flags]
        if missing:
            have = ", ".join(f"{bit}={flags[bit]}" for bit in sorted(flags))
            bad.append(f"{name}: no flag at bit {missing} (has {have})")
    for line in bad:
        print(line)
    print(f"{len(bad)} script(s) with a gap in the user flag table")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
