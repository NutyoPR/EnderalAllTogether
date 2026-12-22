#!/usr/bin/env python3
"""Lists the scripts we override that Enderal SE changed since the version they're based on (tools/upstream_ref.txt),
from Enderal's open sources. Run it when Enderal SE updates; then carry each listed diff into our copy and move
upstream_ref.txt to the new version.

    python3 -I tools/upstream_check.py [<newer ref, default: development>] [--diff]

A ref is a tag (2.1.4.4), a branch or a commit. Scripts that aren't in Enderal's sources (EAT's own) are skipped.
"""
import difflib
import os
import sys
import urllib.error
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
RAW = "https://git.eddoursul.win/enderal/enderalse/raw/{kind}/{ref}/source/scripts/{name}"


def fetch(ref, name):
    """The script's text at ref, or None if it isn't there."""
    kind = "commit" if len(ref) == 40 and all(c in "0123456789abcdef" for c in ref) else "tag" if ref[0].isdigit() else "branch"
    try:
        with urllib.request.urlopen(RAW.format(kind=kind, ref=ref, name=name), timeout=60) as r:
            return r.read().decode("cp1252")
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return None
        raise


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    show = "--diff" in sys.argv
    with open(os.path.join(ROOT, "tools", "upstream_ref.txt")) as f:
        base = f.read().split()[0]
    new = args[0] if args else "development"
    folder = os.path.join(ROOT, "mod", "Source", "Scripts")
    changed = skipped = 0
    for name in sorted(os.listdir(folder), key=str.lower):
        if not name.lower().endswith(".psc"):
            continue
        old = fetch(base, name)
        if old is None:
            skipped += 1
            continue
        now = fetch(new, name)
        if now == old:
            continue
        changed += 1
        print(f"{name}: {'removed' if now is None else 'changed'} in {new}")
        if show and now is not None:
            sys.stdout.writelines(difflib.unified_diff(old.splitlines(True), now.splitlines(True), f"{base}/{name}", f"{new}/{name}"))
    print(f"{changed} override(s) changed upstream between {base} and {new} ({skipped} not in Enderal's sources)")


if __name__ == "__main__":
    main()
