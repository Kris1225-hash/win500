#!/usr/bin/env python3
"""geticons.py BENCH_ROOT OUTDIR : pull the app icons for the w5shell apps out of the bench's own
Windows files (so no Microsoft artwork has to live in this repo). winver's icon is drawn here."""
import os, sys, struct, pefile
from PIL import Image, ImageDraw
root, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)

def ico_from_pe(path, dst, maxpx=48, only32=True):
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_RESOURCE"]])
    res = {}
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        for n in t.directory.entries:
            l = n.directory.entries[0]
            res[(t.id, n.id if n.id is not None else str(n.name))] = pe.get_data(l.data.struct.OffsetToData, l.data.struct.Size)
    groups = [k for k in res if k[0] == 14]          # resource directory order: named groups first
    gd = res[groups[0]]; cnt = struct.unpack_from("<H", gd, 4)[0]
    ents = [struct.unpack_from("<BBBBHHIH", gd, 6 + i * 14) for i in range(cnt)]
    small = [e for e in ents if (e[0] or 256) <= maxpx]
    deep = [e for e in small if e[5] == 32]
    ents = (deep if only32 else []) or small or ents[:1]
    hdr = struct.pack("<HHH", 0, 1, len(ents)); off = 6 + 16 * len(ents); body = b""; dirs = b""
    for w, h, cc, r, pl, bc, sz, iid in ents:
        data = res[(3, iid)]; dirs += struct.pack("<BBBBHHII", w, h, cc, r, pl, bc, len(data), off + len(body)); body += data
    open(dst, "wb").write(hdr + dirs + body)
    print("icon %-12s <- %s (%d frames)" % (os.path.basename(dst), path[len(root):], len(ents)))

def find(name):
    for c in ("Windows/SystemResources/%s.mun" % name, "Windows/System32/%s" % name, "Windows/%s" % name):
        p = os.path.join(root, c)
        if os.path.isfile(p): return p
    sys.exit("geticons: %s not found on the bench" % name)

for exe, ico, only32 in (("notepad.exe", "notepad.ico", False), ("Taskmgr.exe", "taskmgr.ico", True),
                         ("control.exe", "control.ico", True), ("explorer.exe", "explorer.ico", True)):
    ico_from_pe(find(exe), os.path.join(out, ico), only32=only32)

imgs = []
for n in (16, 24, 32, 48, 256):
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    pad = max(1, n // 16); g = max(1, n // 16); s = (n - 2 * pad - g) // 2
    for r in range(2):
        for c in range(2):
            x = pad + c * (s + g); y = pad + r * (s + g)
            d.rectangle([x, y, x + s - 1, y + s - 1], fill=(0, 120, 212, 255))
    imgs.append(im)
imgs[-1].save(os.path.join(out, "winver.ico"), sizes=[(i.width, i.height) for i in imgs], append_images=imgs[:-1])
print("icon winver.ico     <- drawn")
