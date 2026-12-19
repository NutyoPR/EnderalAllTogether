#!/usr/bin/env python3
"""Reads which Papyrus fragment runs where from a plugin's records: quest stages (QUST) and scene begin, end and phase
fragments (SCEN), with the record's other scripts and their properties left out. Compiled fragment scripts only name
their functions (Fragment_7); the plugin says that Fragment_7 is stage 20.

    python3 -I tools/esm_fragments.py <plugin.esm> [<form ID hex> ...]

Prints one line per fragment: record type, form ID, editor ID, parent quest (scenes), where it runs, script and
function. Without form IDs it
prints every quest, scene and dialogue line that has fragments. Handles compressed records; reads only GRUP, QUST,
SCEN, DIAL and INFO.
"""
import struct
import sys
import zlib


class Reader:
    def __init__(self, data, pos=0):
        self.data, self.pos = data, pos

    def take(self, fmt):
        size = struct.calcsize("<" + fmt)
        values = struct.unpack_from("<" + fmt, self.data, self.pos)
        self.pos += size
        return values if len(values) > 1 else values[0]

    def wstring(self):
        n = self.take("H")
        s = self.data[self.pos:self.pos + n].decode("cp1252", "replace")
        self.pos += n
        return s


def skip_property(r, version, obj_format):
    r.wstring()
    kind = r.take("B")
    if version >= 4:
        r.take("B")
    skip_value(r, kind, obj_format)


def skip_value(r, kind, obj_format):
    sizes = {1: 8, 3: 4, 4: 4, 5: 1}
    if kind in sizes:
        r.pos += sizes[kind]
    elif kind == 2:
        r.wstring()
    elif kind in (11, 13, 14, 15):
        count = r.take("I")  # before moving pos: take() moves it too
        r.pos += count * sizes[kind - 10]
    elif kind == 12:
        for _ in range(r.take("I")):
            r.wstring()
    elif kind != 0:
        raise ValueError(f"property type {kind}")


def skip_scripts(r):
    version, obj_format = r.take("hh")
    for _ in range(r.take("H")):
        r.wstring()
        if version >= 4:
            r.take("B")
        for _ in range(r.take("H")):
            skip_property(r, version, obj_format)
    return version, obj_format


def quest_fragments(vmad):
    r = Reader(vmad)
    skip_scripts(r)
    if r.pos >= len(vmad):
        return []
    r.take("B")
    count = r.take("H")
    r.wstring()  # the fragment script, also named on each fragment
    out = []
    for _ in range(count):
        stage, _, log_index, _ = r.take("HhiB")
        script, function = r.wstring(), r.wstring()
        out.append((f"stage {stage} (log entry {log_index})", script, function))
    return out


def scene_fragments(vmad, phases=True):
    r = Reader(vmad)
    skip_scripts(r)
    if r.pos >= len(vmad):
        return []
    r.take("B")
    flags = r.take("B")
    script = r.wstring()
    out = []
    for name, bit in (("scene begin", 1), ("scene end", 2)):
        if flags & bit:
            r.take("B")
            out.append((name, r.wstring(), r.wstring()))
    for _ in range(r.take("H") if phases else 0):
        when = r.take("B")  # 1: phase start, 2: phase completion
        phase, _ = r.take("IB")
        r.wstring()
        function = r.wstring()
        out.append((f"phase {phase} {'start' if when == 1 else 'end' if when == 2 else when}", script, function))
    return out


def records(data, pos, end, wanted):
    while pos < end:
        kind = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        if kind == b"GRUP":
            label = data[pos + 8:pos + 12]
            group_type = struct.unpack_from("<i", data, pos + 12)[0]
            # top groups: only the wanted record types; inner groups of those (scene/quest children) too
            if group_type != 0 or label in wanted:
                yield from records(data, pos + 24, pos + size, wanted)
            pos += size
            continue
        flags, form_id = struct.unpack_from("<II", data, pos + 8)
        body = data[pos + 24:pos + 24 + size]
        pos += 24 + size
        if kind not in wanted:
            continue
        if flags & 0x40000:
            body = zlib.decompress(body[4:])
        yield kind.decode(), form_id, body


def subrecords(body):
    pos, big = 0, None
    while pos + 6 <= len(body):
        kind = body[pos:pos + 4]
        size = struct.unpack_from("<H", body, pos + 4)[0]
        pos += 6
        if kind == b"XXXX":
            big = struct.unpack_from("<I", body, pos)[0]
            pos += size
            continue
        if big is not None:
            size, big = big, None
        yield kind, body[pos:pos + size]
        pos += size


def scene_topics(body):
    """Topics (DIAL form IDs) a scene's dialogue actions say."""
    topics, dialogue = [], False
    for sub, value in subrecords(body):
        if sub == b"ANAM" and len(value) == 2:
            dialogue = struct.unpack("<H", value)[0] == 0
        elif sub == b"DATA" and dialogue and len(value) == 4:
            topics.append(struct.unpack("<I", value)[0])
    return topics


def fragments(path, only=()):
    """(record type, form ID, editor ID, parent quest form ID or 0, where, script, function) for every fragment of a quest
    stage (QUST), a scene (SCEN) or a dialogue line (INFO: the topic's editor ID, its quest, and "line begin/end"; with
    the scene saying it after "in scene" when one does)."""
    data = open(path, "rb").read()
    header_size = struct.unpack_from("<I", data, 4)[0]
    out = []
    topic = (0, "", 0)  # the DIAL whose INFO records follow: form ID, editor ID, quest
    topic_scene = {}    # DIAL form ID -> editor ID of a scene that says it
    lines = []
    for kind, form_id, body in records(data, 24 + header_size, len(data), {b"QUST", b"SCEN", b"DIAL", b"INFO"}):
        if kind == "DIAL":
            fields = dict(subrecords(body))
            quest = struct.unpack("<I", fields[b"QNAM"])[0] if len(fields.get(b"QNAM", b"")) == 4 else 0
            topic = (form_id, fields.get(b"EDID", b"").rstrip(b"\0").decode("cp1252", "replace"), quest)
            continue
        if only and form_id & 0xFFFFFF not in only and not (kind == "INFO" and topic[2] & 0xFFFFFF in only):
            if kind == "SCEN":
                for t in scene_topics(body):
                    topic_scene.setdefault(t, "")
            continue
        editor_id, vmad, parent = "", None, 0
        for sub, value in subrecords(body):
            if sub == b"EDID":
                editor_id = value.rstrip(b"\0").decode("cp1252", "replace")
            elif sub == b"VMAD":
                vmad = value
            elif sub == b"PNAM" and kind == "SCEN" and len(value) == 4:
                parent = struct.unpack("<I", value)[0]
        if kind == "SCEN":
            for t in scene_topics(body):
                topic_scene[t] = editor_id
        if kind == "INFO":
            editor_id, parent = topic[1], topic[2]
        if not vmad:
            continue
        try:
            if kind == "QUST":
                found = quest_fragments(vmad)
            elif kind == "SCEN":
                found = scene_fragments(vmad)
            else:
                found = [(name.replace("scene", "line"), script, function) for name, script, function in scene_fragments(vmad, False)]
                lines.append((len(out), topic[0], len(found)))
        except (ValueError, struct.error, UnicodeDecodeError) as error:
            print(f"{kind} {form_id:08X} {editor_id}: unreadable fragments ({error})", file=sys.stderr)
            continue
        for where, script, function in found:
            out.append((kind, form_id, editor_id, parent, where, script, function))
    for index, topic_id, count in lines:
        scene = topic_scene.get(topic_id)
        if scene:
            for i in range(index, index + count):
                kind, form_id, editor_id, parent, where, script, function = out[i]
                out[i] = (kind, form_id, editor_id, parent, f"{where} in scene {scene}", script, function)
    return out


def image_space_modifiers(path):
    """Editor ID (lower case) -> (animated, seconds). An animated modifier plays for its duration and ends by itself; one
    that isn't holds its look until a script removes it (FadeToBlackHoldImod, MQ06's High One vision loop)."""
    data = open(path, "rb").read()
    header_size = struct.unpack_from("<I", data, 4)[0]
    out = {}
    for _, _, body in records(data, 24 + header_size, len(data), {b"IMAD"}):
        fields = dict(subrecords(body))
        editor_id = fields.get(b"EDID", b"").rstrip(b"\0").decode("cp1252", "replace").lower()
        dnam = fields.get(b"DNAM", b"")
        if editor_id and len(dnam) >= 8:
            animated, seconds = struct.unpack_from("<If", dnam, 0)
            out[editor_id] = (bool(animated), seconds)
    return out


def main():
    only = {int(x, 16) for x in sys.argv[2:]}
    for kind, form_id, editor_id, parent, where, script, function in fragments(sys.argv[1], only):
        quest = f"{parent:08X}" if parent else ""
        print(f"{kind}\t{form_id:08X}\t{editor_id}\t{quest}\t{where}\t{script}\t{function}")


if __name__ == "__main__":
    main()
