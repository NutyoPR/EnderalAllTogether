#!/usr/bin/env python3
"""Make OpenPapyrus.pdb readable by Wine/Proton's dbghelp, so Open Papyrus Profiler works on Linux.

Open Papyrus is built with clang/lld, which writes jump-table labels (S_LABEL32) with segment 0.
Windows' dbghelp ignores that. Wine's dbghelp (wine 11) treats it as a broken record and drops every
symbol of that source file, which includes Engine::BSScript::Internal::CodeTasklet::Process. The
profiler then logs "cannot profile: CodeTasklet::Process is not in OpenPapyrus.pdb" and stays off.

This rewrites those labels in place to segment 1 (.text, where every one of them points), or turns
them into S_SKIP records if the offset is outside .text. The file size, GUID and age stay the same,
so the PDB still matches OpenPapyrus.dll. A copy of the original is kept next to it as .orig.

Usage: fix_openpapyrus_pdb.py path/to/OpenPapyrus.pdb [--check]
Run it again after every Open Papyrus update (each update ships a new PDB). It is safe to run twice.
"""
import shutil
import struct
import sys

S_LABEL32 = 0x1105
S_SKIP = 0x0007


class Msf:
    def __init__(self, data):
        if not data.startswith(b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"):
            raise SystemExit("not an MSF 7.00 PDB")
        self.data = data
        self.bs, _, _, ndir, _, bmap = struct.unpack_from("<6I", data, 32)
        ndb = (ndir + self.bs - 1) // self.bs
        dirblocks = struct.unpack_from("<%dI" % ndb, data, bmap * self.bs)
        d = b"".join(self.block(b) for b in dirblocks)[:ndir]
        ns = struct.unpack_from("<I", d, 0)[0]
        sizes = [0 if s == 0xFFFFFFFF else s for s in struct.unpack_from("<%dI" % ns, d, 4)]
        off = 4 + 4 * ns
        self.blocks = []
        for s in sizes:
            n = (s + self.bs - 1) // self.bs
            self.blocks.append(struct.unpack_from("<%dI" % n, d, off))
            off += 4 * n
        self.sizes = sizes

    def block(self, i):
        return self.data[i * self.bs:(i + 1) * self.bs]

    def stream(self, i):
        return b"".join(self.block(b) for b in self.blocks[i])[:self.sizes[i]]

    def file_offset(self, stream, offset):
        return self.blocks[stream][offset // self.bs] * self.bs + offset % self.bs


def text_size(msf, dbi):
    # DBI optional debug header: stream 5 of its 11 entries holds the section headers
    mod_size, sc_size, secmap_size, filei_size, tsm_size = struct.unpack_from("<5i", dbi, 24)
    ec_size = struct.unpack_from("<i", dbi, 52)[0]
    opt_off = 64 + mod_size + sc_size + secmap_size + filei_size + tsm_size + ec_size
    sect_stream = struct.unpack_from("<H", dbi, opt_off + 5 * 2)[0]
    sh = msf.stream(sect_stream)
    for i in range(0, len(sh), 40):
        name = sh[i:i + 8].rstrip(b"\0")
        if i == 0:
            vsize = struct.unpack_from("<I", sh, i + 8)[0]
            return name, vsize
    raise SystemExit("no section headers")


def modules(dbi):
    mod_size = struct.unpack_from("<i", dbi, 24)[0]
    off, end = 64, 64 + mod_size
    while off < end:
        stream, symsize = struct.unpack_from("<HI", dbi, off + 34)
        p = off + 64
        name_end = dbi.index(b"\0", p)
        name = dbi[p:name_end].decode("latin1")
        p = dbi.index(b"\0", name_end + 1) + 1
        yield name, stream, symsize
        off = (p + 3) & ~3


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    path, check = sys.argv[1], "--check" in sys.argv[2:]
    data = bytearray(open(path, "rb").read())
    msf = Msf(bytes(data))
    dbi = msf.stream(3)
    sect_name, tsize = text_size(msf, dbi)
    if sect_name != b".text":
        raise SystemExit("section 1 is %r, not .text; not touching this PDB" % sect_name)
    fixed = skipped = files = 0
    for name, stream, symsize in modules(dbi):
        if stream == 0xFFFF or not symsize:
            continue
        s = msf.stream(stream)
        off, hit = 4, False
        while off + 4 <= symsize:
            reclen, kind = struct.unpack_from("<HH", s, off)
            if reclen < 2:
                break
            if kind == S_LABEL32 and reclen >= 9:
                lab_off, seg = struct.unpack_from("<IH", s, off + 4)
                if seg == 0:
                    hit = True
                    if lab_off < tsize:
                        fo = msf.file_offset(stream, off + 8)
                        data[fo:fo + 2] = struct.pack("<H", 1)
                        fixed += 1
                    else:
                        fo = msf.file_offset(stream, off + 2)
                        data[fo:fo + 2] = struct.pack("<H", S_SKIP)
                        skipped += 1
            off += reclen + 2
        files += hit
    print("%s: %d labels moved to .text, %d turned into S_SKIP, in %d source files" % (path, fixed, skipped, files))
    if check or not (fixed or skipped):
        if not (fixed or skipped):
            print("nothing to fix")
        return
    backup = path + ".orig"
    try:
        open(backup, "rb").close()
    except FileNotFoundError:
        shutil.copy2(path, backup)
    with open(path, "r+b") as f:
        f.write(data)
    print("written; original kept as " + backup)


if __name__ == "__main__":
    main()
