# win500

**Windows 11 25H2 in a 476 MiB disk.** Not Windows PE, not a "lite ISO" with half the OS
still there. A normal installed Windows 11 (build 26200.6584) that boots, logs on, gets
DHCP and DNS, runs cmd/batch files, and has a working file manager, Task Manager, Control
Panel and Notepad. The whole virtual disk, EFI partition included, is **499,122,176 bytes**.

| | raw | CompactOS (LZX) |
|---|---|---|
| whole disk | 476 MiB (499,122,176 bytes) | 476 MiB |
| NTFS used, freshly built | **416.4 MB** | **208.7 MB** |
| NTFS used after first boot, at rest | 433.0 MB | 225.4 MB |
| free while running (what Windows reports) | ~23 MB | ~226 MB |
| **rebuilt from a stock ISO by `builder/win500`**: fresh / at rest | 415.5 / 431.1 MB | 209.6 / 225.3 MB |

Stock 25H2 takes **22.55 GB** of plain file data once CompactOS is off. That's about
1265 files kept out of ~134,000.

![win500 desktop](docs/img/desktop.png)

![the w5 apps: explorer, Task Manager, Control Panel, winver, regedit, cmd](docs/img/apps.png)

It's built by a script, `builder/win500`, that runs on any Linux with QEMU, or on a
**Proxmox VE** host. You give it a stock Windows 11 ISO and get a VM back:

```
win500 bench     # unattended install of a full Windows 11 "bench" VM + prep       (~20 min)
win500 build     # cut the bench down to the manifest, fix the registry, repack     (~4 min)
win500 compact   # optional CompactOS copy                                         (~5 min)
win500 cdrw      # optional 233 MB ISO that runs the whole thing from RAM          (~3 min)
```

No Microsoft files are in this repository. Everything Windows comes from your own ISO
at build time, including the icons of the replacement apps.

## What works

- boots straight to the desktop with autologon (UEFI, q35, e1000e NIC, std VGA)
- **w5shell**: a small Win32 shell with a Windows 7 style start menu and superbar (this repo, C)
- **explorer.exe** (this repo): a Win7-style frame around the real shell32
  `IExplorerBrowser`. You get the genuine command bar, navigation pane, Quick Access and
  icons, and folders open in the same window
- Task Manager (this repo: processes, performance, end task), Notepad, winver, Control Panel (this repo) + 9 real applets
- cmd, batch files, `reg`, `regedit` (UAC elevates admins silently), `net user`, `ipconfig`, `ping`, `whoami`, `hostname`
- networking: DHCP, DNS (`getaddrinfo`, not only `nslookup`), the e1000e driver
- clean ACPI shutdown from Proxmox

## From a CD, in RAM

`win500 cdrw` turns the finished system into a bootable ISO (BIOS + UEFI, Secure Boot too) that has to
fit a 700 MB CD-RW, or the build fails. It's 233 MB. The same Windows, same desktop, no disk: it loads into
a ramdisk, every write stays in RAM, and a reboot forgets everything. 1 GB of RAM is enough to
boot. After `build` the builder asks if you want it, and can burn it too. Limits and how it
works: [docs/how-it-works.md §9](docs/how-it-works.md#9-booting-from-a-cd-into-ram).

## What doesn't (by design)

- **no Windows Update** (no servicing stack, no CBS, no WinSxS payloads), no Store, no UWP apps, no Edge
- no PowerShell / .NET, no WMI, no `tasklist`/`taskkill`
- no Settings app, and these applets are gone: Programs and Features, Internet Options,
  Sound, Device Manager wizard, Bluetooth, game controllers, Security Center
- no lock screen / logon UI (autologon only, Win+L disabled)
- 23 MB of free space while running is not a lot (CompactOS leaves ~226 MB)

## Quick start

On Proxmox VE (tested on 9.3), or any Linux with QEMU (add `qemu-system-x86 qemu-utils ovmf`;
other distros: [package names](docs/guide.md#any-other-linux)):

```sh
apt install wimtools ntfs-3g gdisk dosfstools genisoimage python3-hivex python3-pefile python3-pil mingw-w64 make
git clone https://github.com/Kris1225-hash/win500 && cd win500/builder
cp win500.conf.example win500.conf     # ISO volids, VM ids, storage, bridge, user/password
./win500 check
./win500 all                           # bench + shell + build + compact
```

The full walkthrough, with what each stage does, what the log should look like and what to
do when it doesn't, is in **[docs/guide.md](docs/guide.md)**.

## How

The short version (long version: [docs/how-it-works.md](docs/how-it-works.md)):

1. **Find what Windows actually touches.** A WPR boot trace (image loads + file I/O) of a
   full install while it boots and a scripted tour opens every app. Add the pre-kernel
   files no trace can see (winload, boot drivers, CatRoot, BCD). That gave the first keep list (~1.3 GB).
2. **Delete everything else, then keep deleting.** Removal candidates were tested in groups on
   8 throwaway VMs at a time, judged by screenshots and functional checks (network, batch files,
   reg.exe, logged-on user, ghosting). A failing group got bisected. Eight rounds, ~4300 files
   removed. Static import checking caught what screenshots can't see.
3. **Replace what's too fat.** The Win11 shell is a XAML monster: the explorer frame's title bar
   alone is a XAML island. w5shell + the replacement explorer/taskmgr/notepad/control/winver
   are ~300 KB of plain Win32 binaries in total.
4. **Shrink what has to stay.** Icon resources get cut to 48 px PNGs. Cursors keep only the
   32 px frame. Security catalogs are a weighted set cover over the kept files.
5. **Fix the registry.** Dead COM classes, interfaces, WinRT classes, SxS winners, driver
   packages and firewall rules all go: 125,000 keys deleted *inside* the running system
   (hivex mass deletion corrupts hives). Then `reg save` and a forced boot-time reorganization
   to compact the hives.
6. **Repack** onto a 476 MiB disk with a 4 MiB FAT16 ESP. Turn off Reserved Storage and the
   ETW autologgers first, otherwise the first boot eats the free space.

The mistakes made along the way are in [docs/lessons.md](docs/lessons.md). There are a lot of them.

## Repository layout

```
builder/win500             the builder (bash; Proxmox VE or plain QEMU)
builder/win500.conf.example
builder/lib/               python helpers: manifest resolver, pruning, catalog cover, registry tools, .mun/cursor slimming
builder/guest/             autounattend template, bench prep + CompactOS scripts (run inside Windows)
manifest/                  the keep list: 1057 files + 52 build-only boot drivers + dirs + whole trees
shell/                     w5shell, explorer, taskmgr, notepad, control, winver + tools (regdel, ps, du, gai, ...)
docs/                      guide, how it works, lessons, w5shell
research/                  the original lab notebook: trace parsing, group testing harness, oracles, removal phases
```

## Legal

This is a research/hobby project. It is not affiliated with or endorsed by Microsoft. Windows
is a trademark of Microsoft Corporation. The repository contains only original code and
lists of file paths. You need your own Windows 11 ISO and a license to run what it builds.
The result is a heavily modified, unsupported Windows that gets no updates. Don't put
anything you care about on it, and don't expose it to the internet.

Code in this repository: MIT license (see [LICENSE](LICENSE)).
