#!/usr/bin/env python3
"""Builds mod/meshes/EnderalAllTogether/HealBeam.nif, the healing beam's model, from Skyrim's own meshes.

The model is Vampiric Drain's life drain stream (Magic\\AbsorbBeam01.nif) painted gold: its two shader layers take
Calia's golden light gradient (GradLightBeam.dds) instead of the red one. It's a flame-type projectile's model (a
stream that travels out and stops on what it hits), so the beam ends where it heals. Beam-type models didn't:
the game draws a plain beam mesh out to the projectile's full range (Calia's beam ran on through the healed player),
and a lightning-type one looked like lightning.

Usage: python3 tools/make_beam_nif.py "<Skyrim Special Edition Data folder with Skyrim - Meshes0/1.bsa>"
Needs the lz4 command line tool (Skyrim SE archives are LZ4 compressed).
"""
import os
import struct
import subprocess
import sys

SOURCE = "meshes\\magic\\absorbbeam01.nif"
ARCHIVES = ["Skyrim - Meshes0.bsa", "Skyrim - Meshes1.bsa"]
GRADIENTS = {b"textures\\effects\\gradients\\GradIllusionDarkThin01.dds": b"textures\\effects\\gradients\\GradLightBeam.dds"}


def read_bsa_file(path, wanted):
    data = open(path, "rb").read()
    magic, version, offset, flags, folders, files, folder_names, file_names, _ = struct.unpack_from("<4sIIIIIIII", data, 0)
    if magic != b"BSA\0" or version != 105:
        sys.exit(f"{path}: not a Skyrim SE archive")
    counts, p = [], offset
    for _ in range(folders):
        counts.append(struct.unpack_from("<QIIQ", data, p)[1])
        p += 24
    records = []
    for count in counts:
        length = data[p]
        folder = data[p + 1:p + length].rstrip(b"\0").decode()
        p += length + 1
        for _ in range(count):
            _, size, at = struct.unpack_from("<QII", data, p)
            records.append((folder, size, at))
            p += 16
    names = data[p:p + file_names].split(b"\0")
    for (folder, size, at), name in zip(records, names):
        if f"{folder}\\{name.decode()}".lower() != wanted:
            continue
        compressed = bool(flags & 4) ^ bool(size & 0x40000000)
        size &= 0x3FFFFFFF
        blob = data[at:at + size]
        if flags & 0x100:  # file names embedded before the data
            blob = blob[1 + blob[0]:]
        if compressed:
            blob = subprocess.run(["lz4", "-d", "-c"], input=blob[4:], capture_output=True, check=True).stdout
        return blob
    return None


def recolor(nif):
    """Swaps the gradient paths. They're sized strings inside the shader blocks, so those blocks change size: the
    header's block size table is updated to match."""
    d = bytes(nif)
    p = d.index(b"\n") + 1
    blocks = struct.unpack_from("<IBII", d, p)[3]
    p += 13 + 4  # version, endian, user version, block count; then BS version
    for _ in range(3):  # author, process script, export script
        p += 1 + d[p]
    type_count = struct.unpack_from("<H", d, p)[0]
    p += 2
    for _ in range(type_count):
        p += 4 + struct.unpack_from("<I", d, p)[0]
    p += 2 * blocks  # block types
    sizes_at = p
    sizes = list(struct.unpack_from(f"<{blocks}I", d, p))
    p += 4 * blocks
    count = struct.unpack_from("<I", d, p)[0]
    p += 8
    for _ in range(count):
        p += 4 + struct.unpack_from("<I", d, p)[0]
    p += 4 + 4 * struct.unpack_from("<I", d, p)[0]  # groups
    header, body, swapped = bytearray(d[:p]), [], 0
    for b in range(blocks):
        block = d[p:p + sizes[b]]
        p += sizes[b]
        for old, new in GRADIENTS.items():
            sized_old = struct.pack("<I", len(old)) + old
            hits = block.count(sized_old)
            if hits:
                block = block.replace(sized_old, struct.pack("<I", len(new)) + new)
                swapped += hits
        sizes[b] = len(block)
        body.append(block)
    if not swapped:
        sys.exit("no gradient swapped: the source mesh changed")
    struct.pack_into(f"<{blocks}I", header, sizes_at, *sizes)
    return bytes(header) + b"".join(body) + d[p:]  # d[p:] is the footer (root list)


def main():
    data = sys.argv[1] if len(sys.argv) > 1 else "."
    nif = None
    for archive in ARCHIVES:
        nif = read_bsa_file(os.path.join(data, archive), SOURCE)
        if nif:
            break
    if not nif:
        sys.exit(f"{SOURCE} not found in {', '.join(ARCHIVES)}")
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mod", "meshes", "EnderalAllTogether", "HealBeam.nif")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "wb").write(recolor(nif))
    print(f"wrote {os.path.normpath(out)}")


if __name__ == "__main__":
    main()
