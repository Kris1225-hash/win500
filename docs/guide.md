# Guide: building win500 yourself

This walks through a complete build on a Proxmox VE host, from a stock ISO to the 476 MiB
VM. It covers what each stage does, roughly how long it takes, what the log should look
like, and what to do when it doesn't. Every stage logs to `$WORK/logs/<stage>.log`.

## 1. What you need

**Host**: Proxmox VE 9 (8 should work as well), root shell. The builder uses `qm`, `pvesm`
and the PVE perl modules, so it has to run on the Proxmox host itself.

**Packages**:

```sh
apt install wimtools ntfs-3g gdisk dosfstools genisoimage \
            python3-hivex python3-pefile python3-pil mingw-w64 make
```

`qemu-img`/`qemu-nbd` come with Proxmox. The `nbd` kernel module is used for a
copy-on-write view of the bench disk.

**Space**:
- VM storage (`DISK_STORE`): the bench is a 40 GB disk with ~23 GB used (thin storage
  recommended), plus a 2 GiB work disk during the build and 2 × 476 MiB for the results
- `WORK`: ~2 GB of scratch (two WIM captures and a qcow2 overlay). Put it on a big
  disk, not on a small root filesystem

**ISOs**, uploaded to a Proxmox ISO storage:
- a **Windows 11 25H2 x64 ISO**. The manifest was recorded on build **26200.6584**
  (en-US, Pro). Other 25H2 builds map mostly automatically; see §9.
- the **virtio-win ISO** (any recent one, from the Fedora virtio-win project). It's only
  used for the QEMU guest agent during the build, and the final image doesn't keep it.

**Time**: ~40 min bench + ~25 min build + ~10 min compact on a mid-range host.

## 2. Configure

```sh
git clone https://github.com/Kris1225-hash/win500
cd win500/builder
cp win500.conf.example win500.conf
$EDITOR win500.conf
```

The important ones:

| setting | meaning |
|---|---|
| `WIN_ISO`, `VIRTIO_ISO` | Proxmox volume ids, e.g. `local:iso/Win11_25H2_English_x64.iso` |
| `ISO_STORE` | storage where the generated unattend ISO is written |
| `BENCH_VMID`, `TARGET_VMID`, `COMPACT_VMID` | three free VM ids (leave `COMPACT_VMID` empty to skip CompactOS) |
| `DISK_STORE` | storage for VM disks: lvmthin, zfs, dir, ... anything that holds raw images |
| `BRIDGE` | bridge for the VMs' e1000e NIC. Setup and the bench prep don't need internet, but it doesn't hurt. |
| `WORK` | scratch directory, ~2 GB |
| `WUSER`, `WPASS` | the Windows account (local admin, autologon) |
| `TIMEZONE`, `KEYBOARD`, `LOCALE` | `UTC`, `0409:00000409` (US), `en-US` by default |

The builder only touches VMs it created. They carry `win500-builder` in their description,
and if one of the ids belongs to something else, it stops.

```sh
./win500 check
```

## 3. `win500 bench`: a full Windows 11 to cut from

What happens:
1. `builder/guest/autounattend.xml.in` is filled in and written to `win500-unattend.iso`
2. the bench VM is created (q35, OVMF without Secure Boot keys, 4 cores, 8 GB, 40 GB SATA,
   e1000e), with the Windows ISO, the unattend ISO and virtio-win attached
3. it boots the Windows ISO. The builder presses space for the "press any key to boot from
   CD" prompt. Setup partitions the disk (ESP, MSR, Windows), installs Pro with TPM/Secure
   Boot/RAM checks bypassed, skips OOBE, creates the local account and logs on.
   The first logon installs the guest agent from the virtio-win ISO.
4. once the agent answers and the user is logged on, `builder/guest/prep.ps1` runs inside:
   - removes all inbox apps except the shell/XAML/OOBE plumbing
   - disables all scheduled tasks and ~30 background services (Update, telemetry, search, ...)
   - turns hibernation off, and **CompactOS off** (the manifest's sizes assume plain files)
   - permanent autologon
   - exports a cleaned boot configuration to `C:\w500\BCD.clean` (no recovery, memtest or
     resume entries; timeout 0)
5. reboot to confirm autologon still works, shut down, snapshot `prepped`

Watch the install in the Proxmox console if you like. The log should end like this:

```
@@BENCH_LOG@@
```

**If it hangs at the start**: the VM may have booted the empty disk and given up before the
CD prompt. Open the console; if it says "press any key", press one. If setup never starts,
check that `WIN_ISO` is a real Windows 11 ISO.

**If the guest agent never answers**: check `VIRTIO_ISO`. The first-logon commands look for
`virtio-win-guest-tools.exe` or `guest-agent\qemu-ga-x86_64.msi` on drives D: to K:.

## 4. `win500 shell`: compile the replacement apps

Takes the icons for notepad, Task Manager, Control Panel and explorer out of the bench
(`geticons.py`), then builds `shell/` with mingw-w64. The output goes to `$WORK/shell`, and the
files to inject go to `$WORK/inject`. `build` runs this by itself if needed.

## 5. `win500 build`: the slim system

The long one. In order:

| step | what | time |
|---|---|---|
| resolve | map `manifest/` onto the bench (`resolve.py`), pick catalogs (`cathash.py`), read the GPT GUIDs, copy + trim the ESP, use `BCD.clean` | 1 min |
| prune | qcow2 overlay on the bench disk via `qemu-nbd`. Delete everything not kept, slim `.mun` icons, capture with wimlib | 3 min |
| work disk | 2 GiB disk on the target VM, GPT with the bench's GUIDs, 4 MiB FAT16 ESP + NTFS, apply, inject the w5 apps | 1 min |
| finalize | boot it, upload `regdel.exe` + key list + `fin.cmd` via the guest agent: settings, ~125k registry deletions, `reg save` all hives. Shut down. Offline: swap in the saved hives, hivex-prune big trees, zero the reorg time, slim cursors, delete the build-only boot drivers | 8 min |
| verify | boot again. The user must be logged on within 4 min; this boot also compacts the hives | 4 min |
| cleanup | delete the guest agent, ETL traces, transaction logs, caches, event logs, temp | 10 s |
| repack | capture, fresh 476 MiB disk, apply, swap it in, destroy the work disk | 2 min |

The log looks like:

```
@@BUILD_LOG@@
```

Numbers to sanity-check:
- `resolve`: **missing** should be a few dozen at most (per-machine caches with random names). If
  it's hundreds, your ISO is a different build, see §9
- `regdel`: ~125,000 keys deleted, **0 failed**
- `final disk`: ~415 MB used of 494 MB

The VM is configured without a guest agent at the end (the image doesn't have one anymore),
so Proxmox's shutdown button uses ACPI.

## 6. `win500 compact`: the CompactOS copy (optional)

Copies the final disk into `COMPACT_VMID` and gives the copy temporary random GPT GUIDs,
because the bench would otherwise see a signature collision with its own disk. It attaches
the copy to the bench and boots it, then runs `compact /c /s /a /i /exe:lzx` with Windows'
own CompactOS exclusions. Then it detaches the copy and restores the GUIDs.

```
@@COMPACT_LOG@@
```

## 7. Check it by hand

Start the VM and open the console. These are the things that broke at some point without any
screenshot showing it:

- [ ] it boots to the w5shell desktop without asking for a password
- [ ] Win+E opens explorer **with content**: This PC, folders with icons, the command bar
- [ ] double-clicking a folder navigates in the same window
- [ ] Ctrl+Shift+Esc → Task Manager; the Processes tab scrolls without jumping back
- [ ] Start → Control Panel → System opens
- [ ] Win+R `cmd`: `ipconfig` shows a DHCP address, `ping one.one.one.one` resolves the name
- [ ] a batch file runs: `echo @echo hi> %TEMP%\t.cmd` then `%TEMP%\t.cmd`
- [ ] `regedit` opens (silent elevation)
- [ ] dragging windows around leaves no stale strips on the desktop
- [ ] the Proxmox "Shutdown" button shuts it down

## 8. Sizes

```sh
./win500 size
```

prints disk bytes and NTFS usage of the target and compact VMs (they must be stopped). At rest
after the first boot, expect ~433 MB raw / ~225 MB CompactOS used. While running, Windows
reports ~40 MB less free space than `df` does at rest (MFT zone and friends).

## 9. When things go wrong

| symptom | likely cause / fix |
|---|---|
| `resolve` reports hundreds of missing files | different Windows build. WinSxS/DriverStore names map automatically, other files don't. Check `$WORK/lists/missing.txt`; anything in System32 that's missing probably moved or was renamed. Add the new paths to `manifest/keep-final.txt`. |
| finalize: "agent not answering" 3 times | the slim system doesn't boot. Open the console. A bugcheck right after the Windows logo usually means a boot driver or a catalog is missing: compare `keep_build.txt` with what the bench loads at boot (`research/` has the kernel debugger setup). |
| `VERIFY FAIL: nobody logged on` | LogonUI is stuck (black screen). Most likely a service the shell needs is disabled or its DLL is missing. Run `FINFILTER=trees,fonts ./win500 build` to rule out the driver-service step. |
| explorer opens but is blank / icons are black | `duser.dll` or `IconCodecService.dll` missing from the keep list |
| batch files do nothing | `srpapi.dll` missing |
| no DHCP address (169.254.x.x) | `dhcpcore6.dll`, `wcmapi.dll` |
| `ping name` fails but `nslookup name` works | `FWPUCLNT.DLL` |
| stale strips of old windows on screen | `cabinet.dll` |
| "critical system driver missing" in winload | a boot-start driver's service is enabled but the `.sys` was pruned. The svc filter disables those; check `genreg.py` output |
| `wimlib-imagex apply` fails on the 476 MiB disk | the system grew. Check `du` on the work disk; something wrote logs during the verify boot |
| `could not allocate` | `DISK_STORE` full, or a storage type that can't do raw images |

`KEEP_WORK=1 ./win500 build` keeps the 2 GiB finalized work disk attached as an unused disk
for inspection. You can mount any of the disks on the host read-only to look around:

```sh
L=$(losetup -fP -r --show $(pvesm path local-lvm:vm-501-disk-1)); ntfs-3g -o ro ${L}p2 /mnt
```

## 10. Changing what's in it

The keep list is `manifest/keep-final.txt` (paths, `{USER}`/`{SID}` placeholders). Add or
remove lines and run `win500 build` again; the bench is only read. `manifest/README.md`
says how to check a change, and `docs/lessons.md` lists what to test that a screenshot
won't show you.
