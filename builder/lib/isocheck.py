#!/usr/bin/env python3
"""isocheck.py ISO MAX_BYTES : the disc fits, and its El Torito catalog has a BIOS and a UEFI entry"""
import os, struct, sys

iso, limit = sys.argv[1], int(sys.argv[2])
size = os.path.getsize(iso)
if size > limit: sys.exit("isocheck: %s is %d bytes, %d over the %d byte limit of a 700MB disc" % (iso, size, size - limit, limit))
f = open(iso, "rb")
def sector(n): f.seek(n * 2048); return f.read(2048)

br = sector(17)
if br[:7] != b"\0CD001\1" or not br[7:].startswith(b"EL TORITO SPECIFICATION"): sys.exit("isocheck: no El Torito boot record")
cat = sector(struct.unpack_from("<I", br, 71)[0])
if cat[0] != 1 or cat[30:32] != b"\x55\xaa" or sum(struct.unpack("<16H", cat[:32])) & 0xFFFF: sys.exit("isocheck: bad boot catalog")

def entry(off):   # bootable flag, load address inside the file
    return cat[off] == 0x88 and 0 < struct.unpack_from("<I", cat, off + 8)[0] * 2048 < size
found = {cat[1]} if entry(32) else set()
off = 64
while off + 64 <= len(cat) and cat[off] in (0x90, 0x91):   # section headers: platform id, number of entries
    n = struct.unpack_from("<H", cat, off + 2)[0]
    if n and entry(off + 32): found.add(cat[off + 1])
    if cat[off] == 0x91: break
    off += 32 + 32 * n
for pid, name in (0, "BIOS"), (0xEF, "UEFI"):
    if pid not in found: sys.exit("isocheck: no bootable %s entry in the boot catalog" % name)
print("isocheck: %d bytes, %.1f MB below the limit, boots BIOS + UEFI" % (size, (limit - size) / 1e6))
