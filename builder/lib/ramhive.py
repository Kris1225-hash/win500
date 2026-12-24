#!/usr/bin/env python3
"""ramhive.py WIN PE SCRATCH_MB : make a win500 volume boot from a WIM in a ramdisk, on any PC

WIN is the mounted win500 volume, PE the files taken out of the ISO's own boot.wim.

1. Drivers. The disk build only keeps the drivers of the VM it was built in and can't install
   others, so on any other machine keyboard, mouse and network would be dead. WinPE's driver
   store, INFs and driver installer go back in, with its DriverDatabase, and the services that
   the build disabled because their .sys was gone get switched on again.
2. The ramdisk stack, which is part of the above except for two filters only WinPE has:
     WIMFsf    shows the files inside the WIM as the boot volume
     FBWF      keeps every write to that volume in RAM
3. Settings:
     SystemBootDriveLetter 'C'   WinPE uses X:, win500's registry and profile are full of C:\\
     FBWF scratch size           how much can be written before the "disk" is full
     Setup\\CmdLine              booted as WinPE (which a ramdisk boot has to be), Windows restarts
                                 right away if there is no setup command. This one just says setup
                                 is over, and then the normal autologon goes ahead
     SanPolicy / NoAutoMount     the PC's own disks stay offline, nothing gets written to them by accident
"""
import os, re, shutil, struct, sys
import hivex

win, pe_root, mb = sys.argv[1], sys.argv[2], int(sys.argv[3])

def path(root, rel):          # case-insensitive join, the part that doesn't exist is taken as is
    cur, parts = root, rel.strip("/").split("/")
    for i, x in enumerate(parts):
        c = [e for e in os.listdir(cur) if e.lower() == x.lower()] if os.path.isdir(cur) else []
        if not c: return os.path.join(cur, *parts[i:])
        cur = os.path.join(cur, c[0])
    return cur

# --- files: whatever win500 already has stays
hive, pehive = path(win, "Windows/System32/config/SYSTEM"), path(pe_root, "Windows/System32/config/SYSTEM")
added, size = set(), 0
for dp, _, fns in os.walk(pe_root):
    for f in fns:
        src = os.path.join(dp, f); rel = os.path.relpath(src, pe_root)
        if src == pehive: continue
        dst = path(win, rel)
        if os.path.lexists(dst): continue
        os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(src, dst)
        added.add(rel.lower()); size += os.path.getsize(src)

# --- registry
raw = open(hive, "rb").read(12)
# lessons.md: never edit a hive with a pending log, Windows would replay the log over the edit
if raw[:4] != b"regf" or raw[4:8] != raw[8:12]: sys.exit("ramhive: SYSTEM has pending changes, boot the VM once and shut it down cleanly")
h, pe = hivex.Hivex(hive, write=True), hivex.Hivex(pehive)
CS = "ControlSet001"

def find(hv, p, create=False):
    n = hv.root()
    for k in p.split("\\"):
        c = hv.node_get_child(n, k)
        if c is None:
            if not create: return None
            c = hv.node_add_child(n, k)
        n = c
    return n
def values(hv, n): return [{"key": hv.value_key(v), "t": hv.value_type(v)[0], "value": hv.value_value(v)[1]} for v in hv.node_values(n)]
def merge(src, dst):          # add what's missing, change nothing that's there
    old = values(h, dst); have = {v["key"].lower() for v in old}
    new = [v for v in values(pe, src) if v["key"].lower() not in have]
    if new: h.node_set_values(dst, old + new)
    for c in pe.node_children(src):
        name = pe.node_name(c); d = h.node_get_child(dst, name)
        merge(c, h.node_add_child(dst, name) if d is None else d)
def get(hv, n, name):
    for v in hv.node_values(n):
        if hv.value_key(v).lower() == name.lower(): return v
def dword(p, name, v): h.node_set_value(find(h, p, True) if isinstance(p, str) else p, {"key": name, "t": 4, "value": struct.pack("<I", v)})

for k in ("DriverDatabase", CS + "\\Services\\Ramdisk", CS + "\\Services\\WimFsf", CS + "\\Services\\FBWF"):
    src = find(pe, k)
    if src is None: sys.exit("ramhive: %s is not in the boot.wim SYSTEM hive (different Windows version?)" % k)
    merge(src, find(h, k, True))

on = 0
for n in h.node_children(find(h, CS + "\\Services")):
    st, ty, ip, name = get(h, n, "Start"), get(h, n, "Type"), get(h, n, "ImagePath"), h.node_name(n)
    if st is None or ty is None or h.value_dword(st) != 4 or h.value_dword(ty) not in (1, 2): continue
    f = h.value_string(ip) if ip is not None else "System32\\drivers\\%s.sys" % name
    f = re.sub(r"^(\\systemroot\\|%systemroot%\\|\\\?\?\\c:\\windows\\)", "", f.lower()).replace("\\", "/")
    if "windows/" + f not in added: continue           # only drivers that just came back
    p = find(pe, CS + "\\Services\\" + name); p = get(pe, p, "Start") if p is not None else None
    dword(n, "Start", pe.value_dword(p) if p is not None else 3); on += 1

dword(CS + "\\Control", "SystemBootDriveLetter", ord("C"))
md = find(h, "MountedDevices")                    # the disk install's letters
if md is not None: h.node_delete_child(md)
dword(CS + "\\Services\\FBWF", "WinPECacheThreshold", mb)
dword(CS + "\\Services\\partmgr\\Parameters", "SanPolicy", 3)
dword(CS + "\\Services\\mountmgr", "NoAutoMount", 1)
cmd = r"reg.exe add HKLM\SYSTEM\Setup /v SetupType /t REG_DWORD /d 0 /f"
h.node_set_value(find(h, "Setup"), {"key": "CmdLine", "t": 1, "value": (cmd + "\0").encode("utf-16-le")})
dword("Setup", "SetupType", 2)
dword("Setup", "SystemSetupInProgress", 0)         # 1 works too, but holds back services: 98 s to the desktop instead of 35
h.commit(hive)
print("ramhive: %d files (%.0f MB) from boot.wim, %d driver services back on, %d MB scratch" % (len(added), size / 1e6, on, mb))
