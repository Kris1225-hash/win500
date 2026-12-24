# Lessons (or: everything that went wrong)

win500 took three days, and a lot of that time went to finding out a test was lying.
These are the mistakes, roughly in the order they happened. Most of them are now a check in
the builder or the test harness.

## Disks and hives

- **Never hivex-write a hive that still has pending `.LOG1/.LOG2` data.** Windows replays the
  log over your edit on the next boot, and the result is garbage. This broke the bench once.
  Edit hives through `reg load` inside a running Windows, or `reg save` them first. A saved
  hive has no pending log.
- **hivex can't mass-delete siblings.** Deleting ~17,000 direct children of
  `SideBySide\Winners` with hivex produced a SOFTWARE hive that hivex itself reads fine and
  Windows can't load: `CRITICAL_PROCESS_DIED` on boot. A/B tested and bisected. Even a
  subset (just the WOW64 winners) is enough to break it. Big *subtree* deletes (CBS,
  WOW6432Node) are fine. Bulk sibling deletes now run inside the guest.
- **`reg import` with `[-key]` silently skips TrustedInstaller-owned keys.** No error at
  all. `regdel.exe` (backup/restore privileges + `NtDeleteKey`) deletes them.
- **`reg save` doesn't compact.** The boot-time hive reorganization does, and it only
  runs when `LastReorganizeTime` says it's due. Zero it.
- **Don't write a hive that might be live.** The first finalize sent its commands while the
  slim system was still doing its first-boot restart. `reg save` never ran, and the offline
  step then hivex-edited the live hives (see above). Now: retry up to 3 times, and refuse to
  touch anything offline unless the `reg save` copies exist.
- **A build script must not reuse an existing disk of whatever size it happens to be.** Also:
  `set -o pipefail`, or `wimlib-imagex apply … | tail -1` hides ENOSPC and the "repack"
  looks like it worked.

## Tests that lied

- **"The guest agent answers" ≠ "Windows works".** The agent comes up long before logon,
  and it also comes up when logon is broken. The real check: a user is logged on.
- **Screenshots can't see**: batch files (`srpapi.dll`), DHCP (`dhcpcore6.dll`,
  `wcmapi.dll`), sockets (`mswsock.dll`), `net.exe` (`logoncli.dll`), core services
  (`umpo`, `umpnpmgr`, `psmsrv`, `bisrv`, `rmclient`, `BrokerLib`). The workers also had their
  network link down, so network breakage was invisible by construction. The harness now checks
  network, batch, `reg.exe` and static imports.
- **"nslookup works" ≠ "DNS works".** `nslookup` talks DNS by itself. Everything else uses
  `getaddrinfo`, which needs `FWPUCLNT.DLL` (the WFP client). It was gone for five
  removal phases before anyone pinged a hostname.
- **A mean-pixel-difference oracle can't see a blank window.** A broken explorer (white)
  vs. a working explorer (mostly white) is a mean difference of ~2-3. So the phase that
  removed `duser.dll` (DirectUI → the folder view can't be created) and `IconCodecService.dll`
  (PNG icons → black squares) passed as "works". A bisection built on that oracle confidently
  pointed at the wrong files. The fix: count strongly-changed pixels, and **look at a few
  "passing" screenshots before trusting any round**.
- **If the reference run is broken, every test passes.** At one point explorer never
  opened in the reference, so no group could "break" it. Look at the REF screenshots first.
- **Ghosting.** Removing `cabinet.dll` made stale strips of old windows stay on screen
  (d2d1 delay-loads it, and DWM's fallback path leaves garbage). It was only noticed by eye.
  Now there's an oracle for it (`research/scripts/ghost.py`).
- **Case sensitivity.** `ls *.dll` on an ntfs-3g mount misses `*.DLL`. A v5-vs-v7 diff
  that used it missed `FWPUCLNT.DLL` the first time.

## Windows internals that bit

- **Autologon still runs LogonUI**, and LogonUI is XAML. `Windows.UI.Xaml.dll` stays.
- **Disabling a Win32 service whose binary is missing can block logon.** Black screen, no
  error. Only kernel/filesystem drivers get disabled now.
- **The Win11 explorer frame is XAML.** Without AppX deployment services, explorer.exe
  never opens a window. With them it opens one with no title bar.
- **Reserved Storage** takes ~38 MB on first boot, and an existing reserve survives turning
  the policy off. It has to be off before the final disk's first boot.
- **ETW autologgers** grow to tens of MB each. Turn them off; don't just delete the `.etl` files.
- **Pre-kernel files aren't in any trace.** winload, boot drivers, CatRoot, `errata.inf`,
  `drvmain.sdb`, boot fonts: found one kernel debugger session at a time.
- **`SHLockShared`/`SHUnlockShared`** are shlwapi ordinals #8/#9, with no name export.
- **A 4-8 MiB FAT16 ESP** needs `mkfs.fat -F 16 -s 1`; the default cluster size refuses.
- **Windows' runtime free space ≠ ntfs-3g's free space** (MFT zone, etc.). Expect ~40 MB
  less free while running than `df` says at rest.

- **Booted as WinPE without a setup command, Windows restarts within seconds.** No bugcheck, no message:
  it just looks like a boot loop. Found by accident, because the debug image had a
  `cmd.exe` in `Setup\CmdLine` and that one reached the desktop.
- **Putting a driver's `.sys` back isn't enough.** The build disables services whose file is gone. A USB
  keyboard got detected, installed and bound to `kbdhid`, and did nothing: `Start` was still 4.

## The builder / environment

- **A local account named like the computer never becomes an admin.** The builder's first
  test used `win500` for both. Setup created the user, then "add win500 to Administrators"
  resolved the name as the *machine*, so the user stayed a standard user. Explorer
  only runs `HKLM\RunOnce` (where the first-logon commands live) for admins, so the guest
  agent never got installed and nothing said why. `win500 check` refuses that config now.

- **A hand-made bench hides hand-made tweaks.** The original bench had its pagefile turned off at
  some point, and that never got written down. The builder's fresh bench kept the automatic
  pagefile, and only a registry diff between the old and the new image caught it (a 476 MiB
  disk with an automatic pagefile fills itself at boot). Everything the image depends on is
  now set in `fin.cmd`, not left to the bench's history. Diffing a rebuild against the
  known-good image is worth the ten minutes.
- **Don't edit a bash script while it runs.** bash reads the file as it goes, and a run died
  with a "syntax error" in a line that didn't exist yet when it started. The builder is now
  one `{ … }` block, which bash parses completely before running.
- Big temp files (WIMs, CSV traces) go on a big disk, **not** `/var/tmp` on a small root
  filesystem (that filled a Proxmox root to 100% once).
- `nohup … &` inside a non-interactive tool call gets killed with the call. Use a real
  background job.
- zsh doesn't word-split unquoted `$VAR`. Bash scripts, or `${=VAR}`.
- `x=$(func)` runs `func` in a subshell. If `func` records a loop device for cleanup, the
  parent never sees it. The builder's helpers set variables instead.
- `sendkey` typing into an en-GB guest: `"` comes out as `@`, and `&`/`%` get eaten. Upload
  a script with the guest agent instead of typing it.
