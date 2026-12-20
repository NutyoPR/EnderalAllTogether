#!/usr/bin/env python3
"""Builds mod/EnderalAllTogether.esp from the player's own Enderal SE plugins.

Turns Second Breath (ranks I-V) and the Staff of Healing into channeled spells with a visible
golden beam, like Lightning: Calia's healing light beam for the spell, a gold life drain stream for the staves. In co-op the old version was a charged, invisible hit on the target actor:
on the partner's game the remote caster's aim never quite matches, so heals kept missing.
A beam is simulated on every game, so the healed player's own game sees it land.

Heal per second matches vanilla: a vanilla cast takes about one second (0.5 s charge plus the release),
so one second of beam heals, costs and adds fever like one old cast (VANILLA_CAST_SECONDS). Arcane fever: it builds up while the
beam heals (_EAT_ChanneledArcaneFever.psc) with one message when you let go. Elixir and the NPC
versions are left alone.

Usage: python3 tools/make_esp.py "<path to the Enderal SE folder with Skyrim.esm>"
"""
import os
import struct
import sys
import zlib

MASTERS = ["Skyrim.esm", "Update.esm", "Enderal - Forgotten Stories.esm"]
FS = "Enderal - Forgotten Stories.esm"

# The staves' beam: our copy of Vampiric Drain's life drain stream (AbsorbBeam01: a flame-type projectile, a stream that
# travels out and stops on what it hits) painted gold: tools/make_beam_nif.py's HealBeam.nif, and a gold copy of its red
# light. Its quest sound loop is left out (the spell's cast loop plays). Beam-type models didn't work: the game draws
# a plain beam mesh out to the projectile's full range (Calia's DA09 beam ran on through the healed player), and
# procedural ones look like lightning.
BEAM_SOURCE, BEAM = 0x000ABEFD, 0x03000803
BEAM_SPEED, BEAM_RANGE, BEAM_LIFETIME, BEAM_RELAUNCH = 20000.0, 540.0, 0.0, 0.15
BEAM_MODEL = b"EnderalAllTogether\\HealBeam.nif"
# Second Breath's beam (every rank): our copy of DA09BeamProjectile, Calia's golden healing light, a real beam like
# Lightning. It relaunches like Lightning and each beam lives a little longer than the relaunch, so they join into one
# steady beam (DA09's own: 0.4 s lives, relaunched every 0.001 s, a blinding burst). Same reach as the staves' stream.
# The game draws its plain beam mesh out to the full range, so it can show past the healed player.
SPELL_BEAM_SOURCE, SPELL_BEAM = 0x000D561B, 0x03000813
SPELL_BEAM_LIFETIME = 0.2
# The staves' heal effect: its own copy of the heal so it keeps the stream while Second Breath I shows Calia's beam.
STAFF_HEALTH = 0x03000814
RED_LIGHT, GOLD_LIGHT = 0x000ABEFE, 0x03000812  # MagicLightAbsorbHealthProjectile and our gold copy
# Where a player's gear waits from MQ05's ritual and MQ06's vision until they've spoken to Calia (GearHold.cpp): a chest
# of its own in SichereTruhe, Enderal's holding cell that no player enters (its RemoveAllItems trash container is there),
# so Skyrim Together, which syncs containers of the cell a player is in, never sees it; each game keeps its own player's
# gear. Vanilla's chest, MQ05ContainerREF in SuntempleKuratorium, is synced: whoever reached it first kept their gear
# and the others' was replaced by theirs. The cell is Enderal's own version, copied unchanged.
GEAR_HOLD_CELL, GEAR_HOLD_CELL_BLOCK, GEAR_HOLD_CELL_SUBBLOCK = 0x0005BCD3, 9, 1  # SichereTruhe (interior block 9, sub-block 1)
GEAR_HOLD, GEAR_HOLD_BASE = 0x03000820, 0x0003BE54  # persistent chest; base _00E_MQ05Container ("My Chest", doesn't respawn)
GOLD = bytes([255, 196, 92])  # light colour (r, g, b)
# A beam hits many times a second and every hit is a new effect on the target, so everything a hit shows is added again
# each time. Hits use an empty impact data set (without any set the game played its default punch sound on every hit),
# no hit shader (it flickered) and no hit art (Restoration's swirl stacked into a white ball over the target).
# _00E_VisionControl plays that glow and swirl once per channel instead.
NO_IMPACT = 0x03000805
# Restoration's heal swirl is an art object (HealTargetFX), which Papyrus can only play through a visual effect: ours.
HEAL_SWIRL_ART, HEAL_SWIRL = 0x0003F1B4, 0x03000815
# Where the beam lands: a small golden flash, Calia's own beam impact (DA09LightBeamImpact01.nif), as the projectile's
# explosion (Skyrim's own beams do the same; impact sets only show on walls and floors, not on actors). Each hit
# leaves one, so sweeping the beam leaves a short fading trail. Copied from the Labyrinthian beam's impact explosion:
# no force, no damage, no sound.
PROJ_EXPLOSION = 0x2  # projectile flag: explodes where it hits
BEAM_POP_SOURCE, HIT_POP = 0x0010A292, 0x03000810
HIT_FLASH_MODEL = b"Magic\\DA09LightBeamImpact01.nif"

# Tavern games in co-op (_SAG_PlayCards_MainScript): the partner is asked whether to watch from the player's seat.
WATCH_MESSAGES = {0x0300080E: (b"_EAT_TavernWatchCardsMSG", b"Your partner is playing Battle of Treomar."),
                  0x0300080F: (b"_EAT_TavernWatchDiceMSG", b"Your partner is playing Morala's Dice.")}
# Restoration's own concentration sounds (RestoreHealthConcSelf): draw, charge, ready, release, cast loop.
HEAL_SOUNDS = [(0, 0x0003E957), (1, 0x00056622), (2, 0x0003F363), (3, 0x00057C61), (4, 0x0003E958)]

# Fast Reflexes (blocking a power attack) and Steadfast (hit below 15% health) cast PerkQuickReflexes, whose only effect
# slowed time for a second. Now it lasts 2 seconds and gives a hidden perk while it does: half weapon damage (Mod Incoming
# Damage; spells stay as they are, so a partner's heal isn't halved too), no stagger.
QUICK_REFLEXES_SPELL, QUICK_REFLEXES_EFFECT = 0x000D8C31, 0x000D8C32
REFLEXES_PERK, REFLEXES_SECONDS = 0x03000804, 2
FAST_REFLEXES, STEADFAST = 0x00069D6C, 0x00069D6D
PERK_TEXT = {
    FAST_REFLEXES: b"Blocking during an enemy's power attack gives you 2 seconds of half weapon damage and no stagger.",
    STEADFAST: b"Blocking and heavy armor is 5 percent more effective when your Stamina is half-filled. Furthermore, "
               b"when your Health falls below 15 percent, enemy attacks give you 2 seconds of half weapon damage and no stagger.",
}
MOD_ATTACK_DAMAGE, MOD_INCOMING_STAGGER, MOD_INCOMING_DAMAGE, MULTIPLY = 35, 33, 36, 3  # perk entry points (tabs: 3, 2, 3), function
MGEF_IMAGE_SPACE, MGEF_PERK = 132, 136  # MGEF DATA offsets: image space modifier while the effect lasts, perk to apply

# Arcane fever at 100 killed you (_00E_EPUpdateFunctions). In co-op you respawn instead of reloading, and the script then
# thought you were still dead: the fever system stopped and the fever kept climbing past 100. Now 100 gives the
# "Overwhelming Arcane Fever" ability until the fever drops below 100 again: Magicka and Stamina gone, attacks deal no
# damage (a hidden perk), and the screen turns red (the effect's image space, so it survives saving and loading).
# Health stays: taking it would kill you again. Copies of Enderal's 40 fever stage and of its Damage Health effect.
FEVER_STAGE_40, DAMAGE_HEALTH_CONSTANT, BERSERKER_IMOD = 0x0010375A, 0x000FFCDF, 0x000FD7DB
FEVER_IMOD, FEVER_MAGICKA, FEVER_STAMINA, FEVER_100, FEVER_PERK = 0x03000806, 0x03000807, 0x03000808, 0x03000809, 0x0300080A
MAGICKA, STAMINA, HIDE_IN_UI = 25, 26, 0x8000
FEVER_DRAIN = 10000.0  # more than anyone's Magicka or Stamina: both read 0 while it lasts
FEVER_RED = (1.0, 0.0, 0.0, 0.6)  # tint (r, g, b, strength); 0.8/0.05/0.05 at 0.45 came out purple in Enderal's light
# The red screen and the no-damage perk sit on their own hidden effect, a copy of Enderal's _00E_AbSlowTime (an ability
# effect that shows an image space); with them on the Magicka effect, Magicka wasn't taken.
ABILITY_SCREEN, FEVER_SCREEN = 0x0013FB3D, 0x03000811
FEVER_100_NAME = b"Overwhelming Arcane Fever"
FEVER_100_TEXT = (b"Your Magicka and Stamina are gone and your attacks deal no damage until your Arcane Fever "
                  b"falls below 100.")
CONCENTRATION, AIMED = 2, 2
# A short charge before the beam fires: the hand glows and the charge sound plays, so the beam doesn't just pop out.
# Concentration spells can charge (Enderal's Ice Breath charges for a second).
CHARGE_SECONDS = 0.25

# Effects only these spells use: changed in place.
OVERRIDE_MGEF = [
    0x0202F1DD, 0x0202F1DE, 0x0202F1DF, 0x0202F1E0,  # RestoreHealthFFActor25..100
    0x0202F1E1, 0x0202F1E3, 0x0202F1E4, 0x0202F1E5,  # PerkRestoreStaminaFFActor25..100
]
ARCANE_FEVER = 0x0202F112  # _00E_IncreaseArcaneFeverFFTarget: fever once per cast, replaced by a channeled copy
# Effects that NPC spells (HealOther, *_SecondBreath_NPC) share: copied to new light records.
NEW_HEALTH, NEW_STAMINA, NEW_FEVER = 0x03000800, 0x03000801, 0x03000802
COPY_MGEF = {0x0001CEA7: (NEW_HEALTH, "_EAT_RestoreHealthConcAimed"),
             0x0004E93F: (NEW_STAMINA, "_EAT_PerkRestoreStaminaConcAimed"),
             ARCANE_FEVER: (NEW_FEVER, "_EAT_ChanneledArcaneFever")}
# The channeled fever effect's script and its properties (same forms the original script uses).
FEVER_SCRIPT = "_EAT_ChanneledArcaneFever"
FEVER_PROPERTIES = [("PlayerREF", 0x00000014),
                    ("_00E_Class_Thaumaturge_P07_MentalExpert", 0x00069D07),
                    ("_00E_Player_sArcaneFeverIncreased", 0x00036F95),
                    ("_00E_FS_IncreaseArcaneFeverM", 0x0202F10B),
                    ("_EAT_ChanneledArcaneFeverME", NEW_FEVER)]
SPELLS = [0x0201F0D3, 0x0201F0D5, 0x0201F0D4, 0x0201F0D6, 0x0201F0D2]  # _07E/_14E/_22E/_32E/_55E_SecondBreath
STAFF_ENCH = 0x00029B6E  # StaffEnchHealOther (both Staffs of Healing)

# No ability may change game speed in co-op (it slows one game, or everyone, and desyncs): these Slow Time effects of
# talents and perks become inert script effects. The spells, scripts and conditions that use them stay as they are.
# Story slowdowns stay: visions and memories (_00E_Vision_TimeEffect), the MQ12b ritual, quest scenes (_00E_Game_SlowTimeME).
# Eye of the Storm stays too: it slows every player's game at once (_00E_A2_EyeOfTheStormSC.psc, ShareSlowTime).
SLOW_TIME, INERT = 37, 1  # effect archetypes
NO_SLOW_TIME_SKY = [
    0x000EEEB5,  # _00E_A2_GhostwalkFreezeTimeEffect  Ghostwalk target selection
    0x000EEF96,  # _00E_A2_EldritchBloodFreezeTimeME  Eldritch Blood target selection
    0x0010D1B1,  # _00E_A2_SkyfallSelectionME         Skyfall target selection
    0x000D8C32,  # PerkQuickReflexesEffect            Quick Reflexes perk
]
NO_SLOW_TIME_FS = [0x0202F0AA]  # _00E_FS_Theriantrophist_TransformSlow_ME  transforming into the wolf
# The target selection abilities also slowed the player to a tenth of their speed (_00E_SlowSelfMENoDisable, made to
# match the slowed world). With time no longer slowed that only cripples the player, so the effect is taken out.
SLOW_SELF = 0x000EEEEB
SELECTION_SPELLS = [
    0x000EEF95,  # _00E_A2_EldritchBloodAbSelectionSP
    0x000EEEAE,  # _00E_A2_GhostwalkAbSelectionSP
    0x0010D1B5,  # _00E_A2_SkyfallSelectionSP
]
PER_SECOND = {0x0001CEA7, 0x0004E93F, ARCANE_FEVER} | set(OVERRIDE_MGEF)  # per second now
# One vanilla cast cycle (0.5 s charge + release). Beam values per second = vanilla value / this.
VANILLA_CAST_SECONDS = 1.0


def subrecords(body):
    out, o, big = [], 0, None
    while o < len(body):
        t = body[o:o + 4].decode("latin1")
        size = struct.unpack_from("<H", body, o + 4)[0]
        if t == "XXXX":
            big = struct.unpack_from("<I", body, o + 6)[0]
            o += 10
            continue
        if big is not None:
            size, big = big, None
        out.append([t, bytes(body[o + 6:o + 6 + size])])
        o += 6 + size
    return out


def read_records(path, want):
    data = open(path, "rb").read()
    found = {}

    def walk(off, end):
        while off < end:
            typ = data[off:off + 4]
            size = struct.unpack_from("<I", data, off + 4)[0]
            if typ == b"GRUP":
                walk(off + 24, off + size)
                off += size
                continue
            flags, fid = struct.unpack_from("<II", data, off + 8)
            if fid in want:
                body = data[off + 24:off + 24 + size]
                if flags & 0x40000:
                    body = zlib.decompress(body[4:])
                found[fid] = (typ.decode(), flags & ~0x40000, subrecords(body))
            off += 24 + size

    header = struct.unpack_from("<I", data, 4)[0]
    walk(24 + header, len(data))
    return found


def read_strings(folder, plugin):
    """English string tables of a localized plugin, by id."""
    table = {}
    base = os.path.splitext(plugin)[0].lower() + "_english."
    for name in os.listdir(os.path.join(folder, "Strings")):
        lower = name.lower()
        if not lower.startswith(base):
            continue
        blob = open(os.path.join(folder, "Strings", name), "rb").read()
        count = struct.unpack_from("<I", blob, 0)[0]
        start = 8 + count * 8
        for i in range(count):
            sid, off = struct.unpack_from("<II", blob, 8 + i * 8)
            pos = start + off
            if lower.endswith(".strings"):
                text = blob[pos:blob.index(b"\0", pos)]
            else:
                length = struct.unpack_from("<I", blob, pos)[0]
                text = blob[pos + 4:pos + 4 + length].rstrip(b"\0")
            table[sid] = text
    if not table:
        sys.exit(f"no English string tables for {plugin} in {os.path.join(folder, 'Strings')} (names and descriptions would be empty)")
    return table


def delocalize(subs, strings, fields):
    """This plugin isn't localized, so string ids become the English text."""
    for sub in subs:
        if sub[0] in fields and len(sub[1]) == 4:
            sub[1] = strings.get(struct.unpack("<I", sub[1])[0], b"") + b"\0"


def set_u32(blob, offset, value):
    b = bytearray(blob)
    struct.pack_into("<I", b, offset, value)
    return bytes(b)


def channel_effect(subs, edid=None, heal_sounds=True, projectile=SPELL_BEAM):
    for sub in subs:
        if sub[0] == "DATA":
            d = bytearray(sub[1])
            struct.pack_into("<I", d, 72, projectile)
            struct.pack_into("<II", d, 80, CONCENTRATION, AIMED)
            struct.pack_into("<I", d, 32, 0)  # hit shader
            struct.pack_into("<I", d, 96, 0)  # hit effect art
            struct.pack_into("<I", d, 100, NO_IMPACT)
            sub[1] = bytes(d)
        elif sub[0] == "SNDD" and heal_sounds:
            sub[1] = b"".join(struct.pack("<II", kind, sound) for kind, sound in HEAL_SOUNDS)
        elif sub[0] == "DNAM" and (b" points of " in sub[1] or b" percent" in sub[1]) and b"per second" not in sub[1]:
            sub[1] = sub[1].rstrip(b"\0").rstrip(b".") + b" per second.\0"
        elif sub[0] == "EDID" and edid:
            sub[1] = edid.encode() + b"\0"


def wstring(text):
    return struct.pack("<H", len(text)) + text.encode()


def fever_vmad():
    """VMAD with one script whose properties are all objects (version 5, object format 2)."""
    blob = struct.pack("<hhH", 5, 2, 1) + wstring(FEVER_SCRIPT) + struct.pack("<BH", 0, len(FEVER_PROPERTIES))
    for name, form in FEVER_PROPERTIES:
        blob += wstring(name) + struct.pack("<BBHhI", 1, 1, 0, -1, form)
    return blob


def channel_effects_list(subs):
    """EFID/EFIT pairs: point at the channeled effects, values become per second (vanilla HPS)."""
    current = None
    for sub in subs:
        if sub[0] == "EFID":
            current = struct.unpack("<I", sub[1])[0]
            if current in COPY_MGEF:
                sub[1] = struct.pack("<I", COPY_MGEF[current][0])
        elif sub[0] == "EFIT" and current in PER_SECOND:
            magnitude, area, duration = struct.unpack("<fII", sub[1])
            # Channeled effects last as long as the beam (no duration), like Enderal's own Boon.
            sub[1] = struct.pack("<fII", magnitude / VANILLA_CAST_SECONDS, area, 0)


def drop_effect(subs, effect):
    """Spell subrecords without one effect (its EFID, EFIT and conditions)."""
    out, skipping = [], False
    for sub in subs:
        if sub[0] == "EFID":
            skipping = struct.unpack("<I", sub[1])[0] == effect
        elif sub[0] not in ("EFIT", "CTDA", "CIS1", "CIS2"):
            skipping = False
        if not skipping:
            out.append(sub)
    if len(out) == len(subs):
        sys.exit(f"effect {effect:08X} not found")
    return out


def per_second_cost(cost):
    return max(1, round(cost / VANILLA_CAST_SECONDS))


def perk_entry(entry_point, tabs, factor):
    """Subrecords of an unconditional entry point that multiplies the value by factor."""
    return [["PRKE", bytes([2, 0, 0])],  # entry point, rank 0, priority 0
            ["DATA", bytes([entry_point, MULTIPLY, tabs])],
            ["EPFT", bytes([1])],  # float
            ["EPFD", struct.pack("<f", factor)],
            ["PRKF", b""]]


def record(typ, fid, flags, subs):
    body = b""
    for name, value in subs:
        if len(value) > 0xFFFF:
            body += b"XXXX" + struct.pack("<HI", 4, len(value)) + name.encode() + struct.pack("<H", 0)
        else:
            body += name.encode() + struct.pack("<H", len(value))
        body += value
    return typ.encode() + struct.pack("<IIIIHH", len(body), flags, fid, 0, 44, 0) + body


def group(label, records):
    body = b"".join(records)
    return b"GRUP" + struct.pack("<I", 24 + len(body)) + label.encode() + struct.pack("<iHHI", 0, 0, 0, 0) + body


def inner_group(label, kind, records):
    """A group inside a top group: label is a number (interior block or sub-block) or a cell's form ID."""
    body = b"".join(records)
    return b"GRUP" + struct.pack("<IIiHHI", 24 + len(body), label, kind, 0, 0, 0) + body


def gear_hold_cell(fs, fs_strings):
    """CELL top group: SichereTruhe as Enderal has it, with the gear holder among its persistent references."""
    typ, flags, subs = fs[GEAR_HOLD_CELL]
    subs = [list(sub) for sub in subs]
    delocalize(subs, fs_strings, ("FULL",))
    cell = record("CELL", GEAR_HOLD_CELL, flags, subs)
    holder = record("REFR", GEAR_HOLD, 0x400, [  # persistent
        ["EDID", b"_EAT_GearHoldREF\0"],
        ["NAME", struct.pack("<I", GEAR_HOLD_BASE)],
        ["DATA", struct.pack("<6f", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0)]])
    children = inner_group(GEAR_HOLD_CELL, 6, [inner_group(GEAR_HOLD_CELL, 8, [holder])])  # cell children: persistent
    return [inner_group(GEAR_HOLD_CELL_BLOCK, 2, [inner_group(GEAR_HOLD_CELL_SUBBLOCK, 3, [cell, children])])]


def overwhelming_fever(sky, sky_strings):
    """Arcane fever 100: red image space, Magicka and Stamina drain effects, and the ability that holds them."""
    typ, flags, subs = sky[BERSERKER_IMOD]  # static (not animated) orange tint while Berserker lasts
    subs = [list(sub) for sub in subs]
    for sub in subs:
        if sub[0] == "EDID":
            sub[1] = b"_EAT_OverwhelmingFeverIMOD\0"
        elif sub[0] == "TNAM":  # tint keys: time, r, g, b, strength
            sub[1] = b"".join(struct.pack("<5f", struct.unpack_from("<f", sub[1], i)[0], *FEVER_RED)
                              for i in range(0, len(sub[1]), 20))
    imods = [record("IMAD", FEVER_IMOD, flags, subs)]

    effects = []
    for new_id, av, edid, name in ((FEVER_MAGICKA, MAGICKA, "_EAT_OverwhelmingFeverMagicka", b"Damage Magicka"),
                                   (FEVER_STAMINA, STAMINA, "_EAT_OverwhelmingFeverStamina", b"Damage Stamina")):
        typ, flags, subs = sky[DAMAGE_HEALTH_CONSTANT]
        subs = [list(sub) for sub in subs]
        for sub in subs:
            if sub[0] == "EDID":
                sub[1] = edid.encode() + b"\0"
            elif sub[0] == "FULL":
                sub[1] = name + b"\0"
            elif sub[0] == "DNAM":
                sub[1] = FEVER_100_TEXT + b"\0" if new_id == FEVER_MAGICKA else b"\0"
            elif sub[0] == "DATA":
                d = bytearray(sub[1])
                struct.pack_into("<i", d, 68, av)
                if new_id != FEVER_MAGICKA:  # one line in the active effects is enough
                    struct.pack_into("<I", d, 0, struct.unpack_from("<I", d, 0)[0] | HIDE_IN_UI)
                sub[1] = bytes(d)
        effects.append(record("MGEF", new_id, flags, subs))
    typ, flags, subs = sky[ABILITY_SCREEN]
    screen = []
    for sub in subs:
        if sub[0] in ("FULL", "KSIZ", "KWDA", "VMAD", "CTDA", "CIS1", "CIS2"):
            continue
        if sub[0] == "EDID":
            sub = ["EDID", b"_EAT_OverwhelmingFeverScreen\0"]
        elif sub[0] == "DATA":
            d = bytearray(sub[1])
            struct.pack_into("<II", d, MGEF_IMAGE_SPACE, FEVER_IMOD, FEVER_PERK)
            sub = ["DATA", bytes(d)]
        screen.append(list(sub))
    effects.append(record("MGEF", FEVER_SCREEN, flags, screen))

    typ, flags, subs = sky[FEVER_STAGE_40]
    delocalize(subs, sky_strings, ("FULL", "DESC"))
    out = []
    for sub in subs:
        if sub[0] in ("EFID", "EFIT", "CTDA", "CIS1", "CIS2"):
            continue
        if sub[0] == "EDID":
            sub = ["EDID", b"_EAT_Arkanistenfieber100\0"]
        elif sub[0] == "FULL":
            sub = ["FULL", FEVER_100_NAME + b"\0"]
        elif sub[0] == "DESC":
            sub = ["DESC", FEVER_100_TEXT + b"\0"]
        out.append(sub)
    for effect in (FEVER_MAGICKA, FEVER_STAMINA):
        out += [["EFID", struct.pack("<I", effect)], ["EFIT", struct.pack("<fII", FEVER_DRAIN, 0, 0)]]
    out += [["EFID", struct.pack("<I", FEVER_SCREEN)], ["EFIT", struct.pack("<fII", 0.0, 0, 0)]]
    return imods, effects, record("SPEL", FEVER_100, flags, out)


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else "."
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mod", "EnderalAllTogether.esp")

    want_sky = {0x0001CEA7, 0x0004E93F, STAFF_ENCH, BEAM_SOURCE, SPELL_BEAM_SOURCE, QUICK_REFLEXES_SPELL, BEAM_POP_SOURCE, ABILITY_SCREEN, RED_LIGHT, FEVER_STAGE_40, DAMAGE_HEALTH_CONSTANT, BERSERKER_IMOD} | set(PERK_TEXT) | set(NO_SLOW_TIME_SKY) | set(SELECTION_SPELLS)
    want_fs = set(OVERRIDE_MGEF) | set(SPELLS) | {ARCANE_FEVER, GEAR_HOLD_CELL} | set(NO_SLOW_TIME_FS)
    sky = read_records(os.path.join(folder, "Skyrim.esm"), want_sky)
    fs = read_records(os.path.join(folder, FS), want_fs)
    missing = want_sky - set(sky) | want_fs - set(fs)
    if missing:
        sys.exit("not found: " + ", ".join(f"{m:08X}" for m in sorted(missing)))
    sky_strings = read_strings(folder, "Skyrim.esm")
    fs_strings = read_strings(folder, FS)

    effects = []
    typ, flags, subs = sky[0x0001CEA7]
    subs = [list(sub) for sub in subs]  # the spell's copy below changes the originals
    delocalize(subs, sky_strings, ("FULL", "DNAM"))
    channel_effect(subs, "_EAT_RestoreHealthConcAimedStaff", projectile=BEAM)
    effects.append(record("MGEF", STAFF_HEALTH, flags, subs))
    for src, (new_id, edid) in COPY_MGEF.items():
        typ, flags, subs = sky[src] if src in sky else fs[src]
        delocalize(subs, sky_strings if src in sky else fs_strings, ("FULL", "DNAM"))
        channel_effect(subs, edid, heal_sounds=new_id != NEW_FEVER)
        if new_id == NEW_FEVER:
            for sub in subs:
                if sub[0] == "VMAD":
                    sub[1] = fever_vmad()
        effects.append(record("MGEF", new_id, flags, subs))
    for fid in OVERRIDE_MGEF:
        typ, flags, subs = fs[fid]
        delocalize(subs, fs_strings, ("FULL", "DNAM"))
        channel_effect(subs)
        effects.append(record("MGEF", fid, flags, subs))

    for fid in NO_SLOW_TIME_SKY + NO_SLOW_TIME_FS:
        src, strings = (sky, sky_strings) if fid in sky else (fs, fs_strings)
        typ, flags, subs = src[fid]
        delocalize(subs, strings, ("FULL", "DNAM"))
        for sub in subs:
            if sub[0] == "DATA":
                if struct.unpack_from("<I", sub[1], 64)[0] != SLOW_TIME:
                    sys.exit(f"{fid:08X} is no longer a Slow Time effect")
                sub[1] = set_u32(sub[1], 64, INERT)
                if fid == QUICK_REFLEXES_EFFECT:
                    sub[1] = set_u32(sub[1], MGEF_PERK, REFLEXES_PERK)  # perk to apply while the effect lasts
        if fid == QUICK_REFLEXES_EFFECT:
            subs = [sub for sub in subs if sub[0] != "VMAD"]  # its slow-time screen blur
        effects.append(record("MGEF", fid, flags, subs))

    typ, flags, subs = sky[BEAM_SOURCE]
    for sub in subs:
        if sub[0] == "EDID":
            sub[1] = b"_EAT_HealBeamProjectile\0"
        elif sub[0] == "DATA":
            d = bytearray(sub[1])
            struct.pack_into("<ff", d, 8, BEAM_SPEED, BEAM_RANGE)
            struct.pack_into("<ff", d, 76, BEAM_LIFETIME, BEAM_RELAUNCH)
            struct.pack_into("<I", d, 40, 0)  # no sound loop of its own: the spell's cast loop plays
            struct.pack_into("<H", d, 0, struct.unpack_from("<H", d, 0)[0] | PROJ_EXPLOSION)
            struct.pack_into("<I", d, 36, HIT_POP)
            struct.pack_into("<I", d, 16, GOLD_LIGHT)
            sub[1] = bytes(d)
        elif sub[0] == "MODL":
            sub[1] = BEAM_MODEL + b"\0"
    subs = [sub for sub in subs if sub[0] != "MODT"]  # texture hashes of the old model
    delocalize(subs, sky_strings, ("FULL",))
    projectiles = [record("PROJ", BEAM, flags, subs)]
    typ, flags, subs = sky[SPELL_BEAM_SOURCE]
    for sub in subs:
        if sub[0] == "EDID":
            sub[1] = b"_EAT_SecondBreathBeamProjectile\0"
        elif sub[0] == "DATA":
            d = bytearray(sub[1])
            struct.pack_into("<ff", d, 8, BEAM_SPEED, BEAM_RANGE)
            struct.pack_into("<ff", d, 76, SPELL_BEAM_LIFETIME, BEAM_RELAUNCH)
            struct.pack_into("<I", d, 40, 0)  # no sound loop of its own: the spell's cast loop plays
            struct.pack_into("<H", d, 0, struct.unpack_from("<H", d, 0)[0] | PROJ_EXPLOSION)
            struct.pack_into("<I", d, 36, HIT_POP)  # Calia's own impact flash where it lands
            sub[1] = bytes(d)
    delocalize(subs, sky_strings, ("FULL",))
    projectiles.append(record("PROJ", SPELL_BEAM, flags, subs))
    typ, flags, subs = sky[RED_LIGHT]
    light = []
    for sub in subs:
        if sub[0] == "EDID":
            sub = ["EDID", b"_EAT_HealBeamLight\0"]
        elif sub[0] == "DATA":
            sub = ["DATA", sub[1][:8] + GOLD + sub[1][11:]]
        light.append(sub)
    lights = [record("LIGH", GOLD_LIGHT, flags, light)]
    impacts = [record("IPDS", NO_IMPACT, 0, [["EDID", b"_EAT_NoImpactSet\0"]])]
    typ, flags, subs = sky[BEAM_POP_SOURCE]
    pop = []
    explosions = []
    for sub in subs:
        if sub[0] == "MODT":
            continue
        if sub[0] == "EDID":
            sub = ["EDID", b"_EAT_HealBeamHitExplosion\0"]
        elif sub[0] == "MODL":
            sub = ["MODL", HIT_FLASH_MODEL + b"\0"]
        pop.append(sub)
    explosions.append(record("EXPL", HIT_POP, flags, pop))
    messages = [record("MESG", fid, 0, [
        ["EDID", edid + b"\0"],
        ["DESC", text + b" Watch the game from their seat? You can't play along, and you're brought back afterwards.\0"],
        ["INAM", struct.pack("<I", 0)],
        ["DNAM", struct.pack("<I", 1)],  # message box
        ["ITXT", b"Watch\0"],
        ["ITXT", b"No\0"],
    ]) for fid, (edid, text) in WATCH_MESSAGES.items()]

    perks = [record("PERK", REFLEXES_PERK, 0, [
        ["EDID", b"_EAT_FastReflexesPerk\0"],
        ["DATA", bytes([0, 0, 1, 0, 1])],  # not playable, hidden
        *perk_entry(MOD_INCOMING_DAMAGE, 3, 0.5),
        *perk_entry(MOD_INCOMING_STAGGER, 2, 0.0),
    ])]
    for fid, text in PERK_TEXT.items():
        typ, flags, subs = sky[fid]
        delocalize(subs, sky_strings, ("FULL", "DESC"))
        for sub in subs:
            if sub[0] == "DESC":
                sub[1] = text + b"\0"
        perks.append(record("PERK", fid, flags, subs))

    typ, flags, subs = sky[QUICK_REFLEXES_SPELL]
    delocalize(subs, sky_strings, ("FULL", "DESC"))
    for sub in subs:
        if sub[0] == "EFIT":
            magnitude, area, duration = struct.unpack("<fII", sub[1])
            sub[1] = struct.pack("<fII", magnitude, area, REFLEXES_SECONDS)
    reflexes_spell = record("SPEL", QUICK_REFLEXES_SPELL, flags, subs)

    fever_imods, fever_effects, fever_spell = overwhelming_fever(sky, sky_strings)
    effects += fever_effects
    perks.append(record("PERK", FEVER_PERK, 0, [
        ["EDID", b"_EAT_OverwhelmingFeverPerk\0"],
        ["DATA", bytes([0, 0, 1, 0, 1])],  # not playable, hidden
        *perk_entry(MOD_ATTACK_DAMAGE, 3, 0.0),
    ]))

    typ, flags, subs = sky[STAFF_ENCH]
    delocalize(subs, sky_strings, ("FULL",))
    for sub in subs:
        if sub[0] == "ENIT":
            d = bytearray(sub[1])
            struct.pack_into("<I", d, 0, per_second_cost(struct.unpack_from("<I", d, 0)[0]))
            struct.pack_into("<I", d, 8, CONCENTRATION)
            struct.pack_into("<I", d, 16, AIMED)
            struct.pack_into("<f", d, 24, CHARGE_SECONDS)
            sub[1] = bytes(d)
    channel_effects_list(subs)
    for sub in subs:
        if sub[0] == "EFID" and struct.unpack("<I", sub[1])[0] == NEW_HEALTH:
            sub[1] = struct.pack("<I", STAFF_HEALTH)
    enchantments = [record("ENCH", STAFF_ENCH, flags, subs)]

    spells = [reflexes_spell, fever_spell]
    for fid in SELECTION_SPELLS:
        typ, flags, subs = sky[fid]
        delocalize(subs, sky_strings, ("FULL", "DESC"))
        spells.append(record("SPEL", fid, flags, drop_effect(subs, SLOW_SELF)))
    for fid in SPELLS:
        typ, flags, subs = fs[fid]
        delocalize(subs, fs_strings, ("FULL", "DESC"))
        for sub in subs:
            if sub[0] == "SPIT":
                d = bytearray(sub[1])
                struct.pack_into("<I", d, 0, per_second_cost(struct.unpack_from("<I", d, 0)[0]))
                struct.pack_into("<f", d, 12, CHARGE_SECONDS)
                struct.pack_into("<II", d, 16, CONCENTRATION, AIMED)
                sub[1] = bytes(d)
        channel_effects_list(subs)
        spells.append(record("SPEL", fid, flags, subs))

    # VisualEffect DATA: art object, effect shader, flags (none: no facing the target, no camera attach)
    visuals = [record("RFCT", HEAL_SWIRL, 0, [["EDID", b"_EAT_HealSwirlVFX\0"], ["DATA", struct.pack("<III", HEAL_SWIRL_ART, 0, 0)]])]

    cells = gear_hold_cell(fs, fs_strings)
    count = len(effects) + len(enchantments) + len(spells) + len(projectiles) + len(impacts) + len(perks) + len(fever_imods) + len(explosions) + len(lights) + len(messages) + len(visuals) + 11 + 7  # and the 11 groups; the cell, its chest and the CELL group with its 4 inner ones
    header = [["HEDR", struct.pack("<fII", 1.71, count, 0x821)],
              ["CNAM", b"Enderal AllTogether\0"],
              ["SNAM", b"Co-op: Second Breath and the Staff of Healing are channeled golden beams; abilities don't slow time on one game only\0"]]
    for master in MASTERS:
        header += [["MAST", master.encode() + b"\0"], ["DATA", struct.pack("<Q", 0)]]
    tes4 = record("TES4", 0, 0x200, header)  # light plugin: takes no load order slot

    with open(out, "wb") as f:
        # Bethesda's group order. Spells and enchantments look up their effects while they load, so MGEF must come
        # first: with SPEL ahead of it Second Breath lost every effect ("No effects found") and crashed on cast.
        f.write(tes4 + group("MGEF", effects) + group("ENCH", enchantments) + group("SPEL", spells) + group("LIGH", lights) +
                group("PROJ", projectiles) + group("EXPL", explosions) + group("IPDS", impacts) + group("IMAD", fever_imods) + group("PERK", perks) + group("MESG", messages) +
                group("RFCT", visuals) + group("CELL", cells))
    print(f"wrote {os.path.normpath(out)}: {len(effects)} effects, {len(enchantments)} enchantment, {len(spells)} spells, "
          f"{len(projectiles)} projectile, {len(perks)} perks")


if __name__ == "__main__":
    main()
