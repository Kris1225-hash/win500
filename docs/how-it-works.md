# How win500 works

This is the long version of how a 22.55 GB Windows 11 install becomes a 476 MiB disk, and
why each step is the way it is. The builder (`builder/win500`) automates all of it. The
`research/` folder has the original scripts that worked these things out.

## 0. Where the space goes

Stock 25H2 Pro, freshly installed, inbox apps removed, CompactOS turned off: **22.55 GB**,
~134,000 files. The final image keeps **1,265 files / 419.6 MB** of file data:

| category | MB | files |
|---|---:|---:|
| System32 binaries (dll/exe/sys/cpl) | 254.1 | 436 |
| drivers, DriverStore, INFs | 44.2 | 133 |
| registry hives | 42.8 | 29 |
| other | 15.0 | 130 |
| NLS / globalization | 14.2 | 120 |
| `.mun` resources (icons, after slimming) | 12.9 | 21 |
| security catalogs (CatRoot) | 11.2 | 151 |
| user profile + ProgramData | 8.5 | 85 |
| WinSxS | 6.2 | 19 |
| MUI language resources | 5.9 | 120 |
| fonts | 4.6 | 19 |

The biggest single files that stay: `Windows.UI.Xaml.dll` (17.8 MB, see §3),
`ntoskrnl.exe` (13 MB), `windows.storage.dll`, `shell32.dll`, `d2d1.dll`,
`windowsudk.shellcommon.dll`, `d3d10warp.dll` (the software renderer: there's no GPU
driver), `dxgkrnl.sys`, `setupapi.dll`, `D3DCompiler_47.dll`, `dwmcore.dll`.

## 1. The keep list: what does Windows actually touch?

You can't reason your way to the file list. 25H2 is too tangled for that, so it was
measured:

- **WPR boot trace** on the bench (`wpr -boottrace -addboot GeneralProfile -addboot FileIO
  -addboot Registry`). Reboot, run a scripted GUI tour (`research/scripts/tour.sh`: start
  menu, explorer, System32, notepad, cmd, Task Manager, regedit + UAC, Control Panel,
  Settings, context menu, Win+X, lock/unlock), stop, `tracerpt` to CSV.
  Every image load and every file open becomes a candidate (`research/scripts/parse*.py`, `build_keep.py`).
- **Pre-kernel files** never show up in a trace, because the trace starts after them:
  `winload.efi`, the boot-start drivers and their import closure (`impclosure.py`,
  `bootclosure.txt`), `CatRoot` catalogs for those drivers, `errata.inf`,
  `drvmain.sdb`, `Boot\Fonts`, the BCD. These were added by hand, one kernel debugger
  session at a time (`kd.sh`: a second Windows VM runs `kd.exe` against the slim VM's serial port).
- **WinSxS isn't optional.** Without the manifests for the assemblies that get loaded
  (common controls v6, GDI+, ...), `wininit` dies with status 14001.

That first list was ~1.33 GB, and it booted to a desktop.

## 2. Deleting the rest: group testing

The trace overestimates. Lots of files get opened and never matter. So every kept file
became a removal candidate. Candidates were tested in groups (`research/scripts/gtest.py`,
`ptest.sh`, `judge.py`):

- 8 worker VMs, each a thin LVM snapshot of the current base image (`freshdisk.sh`).
- A worker boots with group *G* deleted, runs the tour, and every screenshot is compared
  against a reference run.
- The judge checks a lot of things, and every one of them was added after something got past it:
  - mean pixel difference, plus a count of **strongly changed pixels**. A blank explorer
    window (white) vs. a working one (also mostly white) has a mean difference of only ~2.
  - a **ghosting check**: stale framebuffer strips left in the address field of a background window
  - a **logged-on user** via the guest agent (agent answering ≠ desktop working)
  - **network**: interfaces + IP; **batch files** run; `reg query` works
  - a **getaddrinfo** probe (`shell/tools/gai.c`): `nslookup` working doesn't mean DNS works
- A failing group gets bisected. Passing groups get removed for good (`removed_all.txt`).

Eight phases (PB1–PB8, `research/data/phaseB*.txt`) removed ~4300 files.
`learned.json` holds the files that got removed, broke something, and came back:
`srpapi.dll` (batch files), `dhcpcore6.dll`/`wcmapi.dll` (DHCP),
`FWPUCLNT.DLL` (getaddrinfo), `duser.dll` + `IconCodecService.dll` (explorer views and
icons), `cabinet.dll` (d2d1 delay-loads it, and without it you get ghosting), `winbrand.dll`, ...

Screenshots can't see what isn't on the screen, so `research/scripts/impcheck.py` also
checks **static imports** of the keep list. A missing import means a file is either broken or
dead weight. That found 27 MB of dead weight (DLLs whose own imports were already gone),
plus a few things that would have broken.

## 3. Replacing the shell (the "XAML-free" phase)

Win11's shell sits on XAML: the start menu, the taskbar, *and the explorer window
frame*. The title bar, tabs and address bar of a Win11 explorer window are a XAML island
hosted through AppX deployment services. Take those away and explorer.exe never opens a
window at all. Bring them back and you've paid ~30 MB for a title bar.

So the shell got replaced (`shell/`, plain Win32 C, mingw-w64):

| app | size | what |
|---|---:|---|
| `w5shell.exe` | 37 KB | desktop, Win7-style start menu + superbar, tray clock, Win key, Run |
| `explorer.exe` | 77 KB | Win7-style frame around shell32's `IExplorerBrowser` (real DefView, command bar, nav pane) |
| `Taskmgr.exe` | 58 KB | processes (toolhelp), performance graphs, end task |
| `notepad.exe` | 56 KB | Notepad |
| `control.exe` | 50 KB | Control Panel: enumerates the remaining `.cpl` applets |
| `winver.exe` | 25 KB | the About box (the original is a XAML app now) |

`Windows.UI.Xaml.dll` still stays: **LogonUI is XAML**, and it runs even with autologon,
because autologon is just a credential provider inside LogonUI. `consent.exe` + `appinfo`
stay for elevation, with UAC set to elevate admins without asking.

## 4. Building the slim disk

`win500 build`, step by step:

1. **Resolve the manifest** (`builder/lib/resolve.py`). `manifest/keep-final.txt` is a
   list of paths recorded on build 26200.6584, with `{USER}` and `{SID}` templated. Each
   entry is matched case-insensitively, then version/hash-insensitively for WinSxS component
   names and DriverStore folders. `keep-trees.txt` adds whole directories whose file names are
   random (DPAPI master keys, vaults, machine keys, the guest agent).
2. **Catalogs** (`cathash.py`). Each kept PE is Authenticode-hashed (SHA1 + SHA256, flat and
   PE-style). Then a greedy weighted set cover over the catalogs that contain those hashes.
   ~150 of 3,416 catalogs (81 MB) survive, 11 MB.
3. **Prune** a copy-on-write view of the bench: a qcow2 overlay on top of the bench disk,
   attached with `qemu-nbd`. Delete everything not on the list (`prune.py`), slim the
   `.mun` icon resources (`munslim.py`: keep icon frames ≤48 px, re-encode as PNG, rebuild
   `.rsrc`; imageres + shell32 go from 41.9 MB to 6.1 MB), then `wimlib-imagex capture` in
   NTFS-3G mode, so ACLs, reparse points, hard links and short names all survive.
4. **New disk**: GPT with **the bench's disk and partition GUIDs**. The bench's BCD
   identifies the boot and OS partitions by GUID, so cloning the GUIDs keeps it valid
   without running `bcdboot`. The BCD itself is the bench's, exported during prep with
   recovery, memtest and resume entries removed and timeout 0. The ESP is trimmed to en-US,
   three boot fonts and the fallback `bootx64.efi`, which comes to 3.5 MB on a 4 MiB FAT16
   (`mkfs.fat -F 16 -s 1`; the default cluster size refuses a volume that small).
5. **Apply** the WIM, inject the w5shell binaries.

## 5. The registry

The hives start at ~135 MB including their logs (SOFTWARE alone is 79 MB + 24 MB of logs) and end at 43 MB. After deleting
~4300 files, most of that describes things that aren't there anymore.

`genreg.py` reads the hives and the keep list and finds:
- COM classes whose `InprocServer32` DLL is gone (and no `LocalServer32`/`AppID`), plus the
  interfaces whose proxy/stub is one of those classes
- WinRT activatable classes whose `DllPath` is gone
- font registrations for deleted fonts
- kernel/filesystem driver services whose `.sys` is gone (→ `Start=4`)
- whole trees that are useless without servicing: CBS, `WOW6432Node`, .NET NGen queues

`mkwinners.py` adds SideBySide `Winners` keys for assemblies whose manifest is gone (~17,000).
`mkdrvdel.py` adds DriverDatabase packages, INF mappings and device IDs for driver packages
not in the FileRepository and not used by any installed device, plus the firewall rule tables.

**How the deletion happens matters:**
- big subtrees (CBS, WOW6432Node) are deleted **offline with hivex**: fine.
- **thousands of siblings under one key** (Winners, CLSID) deleted with hivex → the hive
  corrupts in a way Windows notices at boot → `CRITICAL_PROCESS_DIED`. So those are deleted
  **inside the running slim system**, by `regdel.exe` (`shell/tools/regdel.c`).
- `reg import` with `[-key]` lines silently skips keys owned by TrustedInstaller.
  `regdel.exe` enables `SeRestorePrivilege`/`SeBackupPrivilege`, opens with
  `REG_OPTION_BACKUP_RESTORE` and calls `NtDeleteKey`, which deletes anything.

Finalize therefore boots the slim system once (with the guest agent, which is removed again
afterwards) and runs `fin.cmd`. That covers the policy tweaks, regdel over ~125,000 keys,
and `reg save` of every hive. Then, offline: the saved hives replace the live ones, hivex
deletes the big trees, and `LastReorganizeTime` in the hive header is zeroed. **`reg save` does
not compact**. The next boot sees a zeroed reorganize time, reorganizes the hives, and that's
what shrinks them. SOFTWARE ends up at ~30 MB of used cells.

**Driver services were a trap**: the first version also disabled *Win32* services whose
binary was missing. One of them blocks LogonUI and the screen just stays black. Only
kernel/filesystem drivers get disabled now. That also fixed a `winload` "critical system
driver missing" error for `isapnp.sys`.

## 6. Not growing back

A slim image that boots fine and then fills itself up isn't done. On first boot:
- **Reserved Storage** grabbed ~38 MB → `ReserveManager\ShippedWithReserves=0`,
  `PassedPolicy=0`. This has to happen *before* the first boot of the final disk, because an
  existing reserve survives the policy change.
- **ETW autologgers** (DiagTrack up to 32 MB, NetCore 22 MB, ReadyBoot 20 MB, ...) →
  `Start=0` for 14 of them; leftover `.etl` files are deleted in cleanup.
- **no pagefile** (`PagingFiles` empty, `SwapfileControl=0`): an automatic pagefile on a 476 MiB
  disk would take whatever is free at boot
- event logs capped at 1 MB, WER off, Prefetch/ReadyBoot cleared, PcaSvc disabled.

## 7. Repack and verify

A verification boot has to reach a **logged-on user** within 4 minutes; the guest agent
answering isn't enough. Then the guest agent, transaction logs, state repository and caches
get deleted, and the system is captured again and applied to a fresh 476 MiB disk. A
freshly written NTFS has no fragmentation and no deleted-file slack: **416.4 MB used**.

## 8. CompactOS

`win500 compact` copies the final disk and attaches it to the bench, with temporary fresh GPT
GUIDs so Windows doesn't see a signature collision. It then runs `compact /c /s /a /i
/exe:lzx` with Windows' own CompactOS exclusions (WimBootCompress.ini): `ntoskrnl`,
`winload`/`winresume`, `wof.sys`, the hives and `PlatformManifest` stay uncompressed. Then
it restores the GUIDs. 416 MB → **209 MB**.

Writing WOF-compressed files needs Windows: ntfs-3g can read them but not write them.

## 9. Booting from a CD into RAM

`win500 cdrw` makes an ISO of the final disk. The question was whether the full image can boot
from a ramdisk or whether it takes a WinPE with the w5 apps on top. It can, but not as is:

| what's missing in the image | what `cdrw` does |
|---|---|
| `wimfsf.sys` (shows a WIM as a volume) and `fbwf.sys` (keeps writes in RAM). A full Windows never has them, only WinPE does | taken from `sources/boot.wim` on your own ISO |
| `ramdisk.sys`, and `winload.exe` for BIOS machines | same place. The build prunes them, a UEFI disk install doesn't need them |
| a boot entry | the ISO's own setup BCDs, which already load `\sources\boot.wim` into a ramdisk |
| the WinPE flag. Without it the kernel stops with `RAMDISK_BOOT_INITIALIZATION_FAILED` (tested) | stays on. It makes Windows restart right after boot if there's no setup command, so `Setup\CmdLine` is a `reg add` that says setup is over. Then autologon runs like on disk |
| drive `C:`. WinPE boots as `X:` | that's one value, `Control\SystemBootDriveLetter`. win500's stays 67 (`C`), so no path in the registry has to change |
| drivers for any other machine. The build keeps those of the build VM, and there's no `drvinst.exe` | WinPE's driver store, INFs and DriverDatabase go back in, and the ~200 driver services that were disabled for having no `.sys` go back on |

All of that happens on a copy (`builder/lib/ramhive.py`); the VM's disk is only read. `boot.wim`
is LZX, 206 MB. bootmgr loads it into RAM whole, so the disc isn't needed after that. The ISO is
made by `oscdimg.exe`, a Windows program, so the bench runs it on a staging disk.
`isocheck.py` then checks the size (at most 700 MiB, 734,003,200 bytes) and that the boot
catalog has both a BIOS and a UEFI entry.

**Nothing persists**: writes go to a 512 MB RAM overlay (`CDRW_SCRATCH_MB`). The PC's own disks stay
offline (`SanPolicy` 3) and get no drive letters.

**Limits**
- network only works with the NIC of the build VM (e1000e in the same PCI slot). Another one gets its
  driver, but never an address: the network setup service isn't in the image, and adding
  WinPE's wasn't enough
- display is the basic driver, sound doesn't exist, same as on disk
