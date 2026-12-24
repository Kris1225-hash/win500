#!/usr/bin/env python3
"""ramhive.py SYSTEM PE_SYSTEM SCRATCH_MB : make a win500 SYSTEM hive boot from a WIM in a ramdisk

Copies the ramdisk stack's keys from the SYSTEM hive of the ISO's own boot.wim (PE_SYSTEM):
  ramdisk   the RAM disk itself (the build prunes it, a disk install never needs it)
  WIMFsf    shows the files inside the WIM as the boot volume
  FBWF      keeps every write to that volume in RAM
and then sets
  SystemBootDriveLetter 'C'   WinPE uses X:, win500's registry and profile are full of C:\\
  FBWF scratch size           how much can be written before the "disk" is full
  Setup\\CmdLine              booted as WinPE (which a ramdisk boot has to be, see docs), Windows restarts
                              right away if there is no setup command. This one just says setup is
                              over, and then the normal autologon goes ahead
  SanPolicy / NoAutoMount     the machine's own disks stay offline, nothing gets written to them by accident
"""
import struct, sys
import hivex

path, pepath, mb = sys.argv[1], sys.argv[2], int(sys.argv[3])
raw = open(path, "rb").read(12)
# lessons.md: never edit a hive with a pending log, Windows would replay the log over the edit
if raw[:4] != b"regf" or raw[4:8] != raw[8:12]: sys.exit("ramhive: SYSTEM has pending changes, boot the VM once and shut it down cleanly")
h, pe = hivex.Hivex(path, write=True), hivex.Hivex(pepath)

def find(hv, p, create=False):
    n = hv.root()
    for k in p.split("\\"):
        c = hv.node_get_child(n, k)
        if c is None:
            if not create: return None
            c = hv.node_add_child(n, k)
        n = c
    return n
def copy(src, dst):
    h.node_set_values(dst, [{"key": pe.value_key(v), "t": pe.value_type(v)[0], "value": pe.value_value(v)[1]} for v in pe.node_values(src)])
    for c in pe.node_children(src):
        name = pe.node_name(c); d = h.node_get_child(dst, name)
        copy(c, h.node_add_child(dst, name) if d is None else d)
def dword(p, name, v): h.node_set_value(find(h, p, True), {"key": name, "t": 4, "value": struct.pack("<I", v)})

CS = "ControlSet001"
keys = [CS + "\\Services\\" + s for s in ("Ramdisk", "WimFsf", "FBWF")] + [CS + "\\Control\\Class\\{9D6D66A6-0B0C-4563-9077-A0E9A7955AE4}"]
db = "DriverDatabase\\"
keys += [db + "DeviceIds\\" + k for k in ("Ramdisk", "Detected\\Ramdisk", "DetectedInternal\\Ramdisk", "Root\\Ramdisk")]
for sub in "DriverInfFiles", "DriverPackages":
    keys += [db + sub + "\\" + pe.node_name(c) for c in pe.node_children(find(pe, db + sub)) if pe.node_name(c).lower().startswith(("ramdisk.inf", "c_ramdisk.inf"))]
for k in keys:
    src = find(pe, k)
    if src is None: sys.exit("ramhive: %s is not in the boot.wim SYSTEM hive (different Windows version?)" % k)
    copy(src, find(h, k, True))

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
h.commit(path)
print("ramhive: %d keys copied from boot.wim, C:, %d MB scratch, local disks offline" % (len(keys), mb))
