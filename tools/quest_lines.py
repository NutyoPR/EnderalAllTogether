#!/usr/bin/env python3
"""Lists the dialogue lines (INFO records) that move a quest along: their script fragment sets a quest stage, shows or
completes an objective, or starts or completes a quest, directly or through the functions it calls (followed into other
scripts by the declared type of what they're called on, a few calls deep). Skyrim Together's party dialogue marks these
options so the party knows which choice matters before voting.

    python3 -I tools/quest_lines.py <dir with .pex> <plugin.esm>... > mod/SkyrimTogetherReborn/QuestLines/Enderal.txt

Output: one "<plugin> <form ID within it>" per line, the plugin being the one that defines the record (an override's
master).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import esm_fragments  # noqa: E402
import pex_dis  # noqa: E402

# Methods of Quest that move it along. "start" only counts on a Quest (Scene.Start is something else).
QUEST_METHODS = {
    "setstage", "setcurrentstageid", "setobjectivedisplayed", "setobjectivecompleted", "setobjectivefailed",
    "completequest", "completeallobjectives", "failallobjectives", "start",
}
MAX_DEPTH = 3


class Scripts:
    def __init__(self, folder):
        self.folder = folder
        self.cache = {}

    def get(self, name):
        key = name.lower()
        if key not in self.cache:
            path = os.path.join(self.folder, key + ".pex")
            try:
                self.cache[key] = pex_dis.load(path) if os.path.exists(path) else None
            except Exception as error:  # noqa: BLE001
                print(f"{key}.pex: unreadable ({error})", file=sys.stderr)
                self.cache[key] = None
        return self.cache[key]

    def is_quest(self, type_name):
        seen = set()
        name = (type_name or "").lower()
        while name and name not in seen:
            if name == "quest":
                return True
            seen.add(name)
            script = self.get(name)
            name = script.parent.lower() if script and script.parent else ""
        return False

    def find_function(self, script_name, function_name):
        """The function, looked up in the script and then its parents."""
        name = (script_name or "").lower()
        seen = set()
        while name and name not in seen:
            seen.add(name)
            script = self.get(name)
            if not script:
                return None, None
            function = script.functions.get(function_name.lower())
            if function:
                return script, function
            name = script.parent.lower() if script.parent else ""
        return None, None


def moves_quest(scripts, script, function, depth, seen):
    key = (script.name.lower(), function.name.lower())
    if key in seen:
        return False
    seen.add(key)

    for op, fixed, extra in function.code:
        if op == "callmethod":
            name, receiver = fixed[0].value, fixed[1]
            receiver_type = script.type_of(function, receiver.value) if receiver.kind == "id" else None
            if name.lower() in QUEST_METHODS and scripts.is_quest(receiver_type):
                return True
            if depth < MAX_DEPTH and receiver_type:
                callee_script, callee = scripts.find_function(receiver_type, name)
                if callee and moves_quest(scripts, callee_script, callee, depth + 1, seen):
                    return True
        elif op == "callstatic" and depth < MAX_DEPTH:
            callee_script, callee = scripts.find_function(fixed[0].value, fixed[1].value)
            if callee and moves_quest(scripts, callee_script, callee, depth + 1, seen):
                return True
    return False


def masters(path):
    data = open(path, "rb").read(1 << 16)
    size = struct.unpack_from("<I", data, 4)[0]
    out = []
    for sub, value in esm_fragments.subrecords(data[24:24 + size]):
        if sub == b"MAST":
            out.append(value.rstrip(b"\0").decode("cp1252"))
    return out


def main():
    folder, plugins = sys.argv[1], sys.argv[2:]
    scripts = Scripts(folder)
    found = {}
    for path in plugins:
        own = os.path.basename(path)
        plugin_masters = masters(path)
        for kind, form_id, _, _, _, script_name, function_name in esm_fragments.fragments(path):
            if kind != "INFO":
                continue
            index = form_id >> 24
            plugin = plugin_masters[index] if index < len(plugin_masters) else own
            key = (plugin, form_id & 0xFFFFFF)
            if key in found and found[key]:
                continue
            script, function = scripts.find_function(script_name, function_name)
            found[key] = bool(script and moves_quest(scripts, script, function, 0, set()))

    print("# Dialogue lines that move a quest along, for Skyrim Together's party dialogue. Made by")
    print("# EnderalAllTogether's tools/quest_lines.py from the plugins' line fragments; don't edit by hand.")
    for plugin, local in sorted(k for k, v in found.items() if v):
        print(f"{plugin} {local:06X}")
    print(f"{sum(found.values())} of {len(found)} lines with fragments move a quest", file=sys.stderr)


if __name__ == "__main__":
    main()
