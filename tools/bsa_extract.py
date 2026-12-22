#!/usr/bin/env python3
"""Extracts files from a Skyrim SE BSA (version 105, LZ4 frames).

    python3 -I tools/bsa_extract.py "<Data>/E - Misc.bsa" <out dir> [--filter scripts/] [--list]

Only paths that start with the filter (lower case, forward slashes) are written.
"""
import argparse
import os
import struct
import sys

import lz4.frame


def read_bzstring(f):
    n = f.read(1)[0]
    return f.read(n).rstrip(b"\0").decode("cp1252")


def entries(path, prefix=""):
    """(path, bytes) of every file whose path (lower case, forward slashes) starts with prefix."""
    with open(path, "rb") as f:
        magic, version, offset, flags, folder_count, file_count, folder_names_len, file_names_len, file_flags, _ = \
            struct.unpack("<4sIIIIIIIHH", f.read(36))
        if magic != b"BSA\0" or version != 105:
            sys.exit(f"{path}: not a v105 BSA (version {version})")
        compressed_default = bool(flags & 0x4)
        embed_names = bool(flags & 0x100)
        folders = [struct.unpack("<QIIQ", f.read(24)) for _ in range(folder_count)]
        records = []
        for _, count, _, _ in folders:
            folder = read_bzstring(f) if flags & 0x1 else ""
            for _ in range(count):
                _, size, data_offset = struct.unpack("<QII", f.read(16))
                records.append((folder, size, data_offset))
        names = f.read(file_names_len).split(b"\0")[: len(records)] if flags & 0x2 else [b""] * len(records)
        for (folder, size, data_offset), name in zip(records, names):
            full = (folder + "\\" + name.decode("cp1252")).replace("\\", "/").lower()
            if not full.startswith(prefix):
                continue
            compressed = compressed_default != bool(size & 0x40000000)
            size &= 0x3FFFFFFF
            f.seek(data_offset)
            if embed_names:
                skip = f.read(1)[0]
                f.read(skip)
                size -= skip + 1
            data = f.read(size)
            if compressed:
                data = lz4.frame.decompress(data[4:])
            yield full, data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bsa")
    ap.add_argument("out")
    ap.add_argument("--filter", default="")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    n = 0
    for path, data in entries(a.bsa, a.filter.lower()):
        n += 1
        if a.list:
            print(path)
            continue
        dest = os.path.join(a.out, *path.split("/"))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as out:
            out.write(data)
    print(f"{n} file(s)", file=sys.stderr)


if __name__ == "__main__":
    main()
