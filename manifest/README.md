# manifest

The keep list: which files of a stock Windows 11 25H2 install survive. These are paths, not
files. The builder maps them onto your own bench install (`builder/lib/resolve.py`).

Recorded on **Windows 11 Pro 25H2, build 26200.6584** (en-US ISO), after the bench prep in
`builder/guest/prep.ps1`.

| file | what |
|---|---|
| `keep-final.txt` | the 1057 files of the final image (catalogs excluded: they're recomputed per build) |
| `keep-build-extra.txt` | 52 boot-start storage drivers the slim system needs until finalize disables their services; deleted afterwards |
| `keep-dirs.txt` | directories that must exist even if empty (profile folders, ProgramData structure, ...) |
| `keep-trees.txt` | directories kept whole because their file names are random per machine (DPAPI master keys, vaults, machine keys) or depend on the virtio-win version (the guest agent) |

Placeholders: `{USER}` = the Windows account name (`WUSER`), `{SID}` = that account's SID on
the bench.

Matching is case-insensitive. If an exact path is missing, WinSxS component names and
DriverStore folder names are matched with version and hash ignored. That way a slightly
different build still maps. Whatever is still missing lands in `$WORK/lists/missing.txt`.
A fresh bench always misses a few dozen runtime files (caches, transaction logs with GUID
names), and that's fine.

## Changing it

- **add a file back**: append its path to `keep-final.txt` and rebuild. Then check that its
  imports are kept too: `research/scripts/impcheck.py` does a static import closure over a
  keep list.
- **remove a file**: delete the line. Then test more than "it boots": log on, explorer, a
  batch file, DHCP, `ping <hostname>`, and no stale screen strips. The things screenshots
  can't see are listed in `docs/lessons.md`.
- **another Windows build**: most paths will still match (fuzzy WinSxS/DriverStore matching).
  New dependencies won't be in the list. `research/` describes how the list was measured
  in the first place: boot trace, group testing, import checking.
