#!/usr/bin/env python3
"""Lists the scripts we override that Enderal SE changed since the version they're based on (tools/upstream_ref.txt),
from Enderal's open sources. Run it when Enderal SE updates; then carry each listed diff into our copy and move
upstream_ref.txt to the new version.

    python3 -I tools/upstream_check.py [<newer ref, default: development>] [--diff]

A ref is a tag (2.1.4.4), a branch or a commit. Needs git: Enderal's repository is fetched shallow and without file
contents into build/enderalse (only --diff downloads the changed files).
"""
import os
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
REPO = os.path.join(ROOT, "build", "enderalse")
URL = "https://git.eddoursul.win/enderal/enderalse.git"


def git(*args):
    return subprocess.run(["git", "-C", REPO, *args], check=True, capture_output=True, text=True).stdout


def fetch(ref):
    """The commit of ref, fetched if needed."""
    spec = ["tag", ref] if ref[0].isdigit() and "." in ref else [ref]  # a version is a tag
    git("fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", *spec)
    return git("rev-parse", "FETCH_HEAD^{commit}").strip()


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    with open(os.path.join(ROOT, "tools", "upstream_ref.txt")) as f:
        base_ref = f.read().split()[0]
    new_ref = args[0] if args else "development"
    if not os.path.isdir(os.path.join(REPO, ".git")):
        os.makedirs(REPO, exist_ok=True)
        git("init", "-q")
        git("remote", "add", "origin", URL)
    base, new = fetch(base_ref), fetch(new_ref)
    ours = {name.lower() for name in os.listdir(os.path.join(ROOT, "mod", "Source", "Scripts")) if name.lower().endswith(".psc")}
    changed = [path for path in git("diff", "--name-only", base, new, "--", "source/scripts").split("\n")
               if path and os.path.basename(path).lower() in ours]
    for path in changed:
        print(path)
        if "--diff" in sys.argv:
            print(git("diff", base, new, "--", path))
    print(f"{len(changed)} override(s) changed upstream between {base_ref} and {new_ref}")


if __name__ == "__main__":
    main()
