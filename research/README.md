# research/ - the lab notebook

These are the scripts that *found* the keep list. They're kept as they were used, with only
the user name, password and host details replaced. They are **not** a polished tool: they
hardcode the original layout (VM 196 = bench, 197 = slim, 198 = kernel debugger + CompactOS
compressor, 980-987 = test workers, everything under `/root/win500` and `/mnt/hdd/win500`,
LVM-thin `pve/...` volumes). For building, use `builder/`. Read these when you want to
redo the measurement for another Windows build, or check how a number was arrived at.

`docs/how-it-works.md` explains the method; this is the map of the files.

## 1. Measuring: what does Windows touch?

| script | what |
|---|---|
| `tour.sh`, `k.sh`, `ss.sh`, `sheet.py` | scripted GUI tour via `qm sendkey` + `screendump`, contact sheets |
| `harvest.py`, `atime_reset.py` | the first, crude pass: NTFS last-access times after a tour |
| `parse2.py`, `parse3.py`, `parsecsv.py` | `tracerpt` CSV of a WPR boot trace → image loads + file I/O per process |
| `build_keep.py`, `keep.py`, `mkkeep.sh`, `whatif.py`, `costs.py`, `agg.py` | trace → keep list, with per-candidate size costs |
| `impclosure.py`, `uclosure.py` | import closure (kernel- and user-mode): the files no trace sees |
| `fsindex.py` | path/size/inode index of the bench |
| `failed.py` | files a slim build tried and failed to open that exist on the bench |
| `kd.sh`, `iter.sh`, `quick.sh` | build → boot under a kernel debugger (second VM runs kd.exe over a serial bridge) → collect the failure |
| `evtx.py`, `evpop.py` | read event logs offline (SCM errors, popups) |

## 2. Removing: group testing

| script | what |
|---|---|
| `freshdisk.sh`, `rebase.sh`, `mkbase.sh` | test workers = thin snapshots of the current base image |
| `ptest.sh`, `launch.sh` | one test: delete a list from a fresh worker, boot, tour, screenshot + functional oracles |
| `gtest.py` | adaptive group testing across 4-8 workers |
| `judge.py`, `pxdiff.py`, `ghost.py`, `exok.py` | the oracles: mean diff, strongly changed pixels, ghosting, explorer content |
| `exbis.py`, `cand8.py`, `mk8.py` | bisection rounds for the later phases |
| `impcheck.py` | static import check of a keep list (finds dead weight and broken files) |
| `cpin.py`, `cptest.sh`, `extest.sh`, `xtest.sh`, `gaitest.sh` | restore-a-list tests (Control Panel, explorer, getaddrinfo) |
| `svcrevert.py`, `hvapply.py`, `finexp.sh` | registry-side experiments (service states, genreg categories) |
| `winprune.py` | **don't use**: hivex mass deletion of SideBySide Winners. It's the thing that corrupts SOFTWARE (`docs/lessons.md`). Kept as evidence. |
| `sigstrip.py`, `hivefree.py`, `hivesize.py` | size experiments (Authenticode tables, hive cell usage) |

## 3. The original pipeline (what `builder/` grew out of)

`mkfinal.py` → `build.sh` → `finalize.sh` → `final.sh` (verify + cleanup) → `repack.sh`, then
`compactos2.sh`. `finalall.sh` chains them. `g` / `c` / `runcmd.sh` / `waitqga.sh` are the
guest-agent helpers.

## data/

| file | what |
|---|---|
| `phaseB1.txt` … `phaseB8.txt` | removal candidates per phase, as tested (tab-separated groups) |
| `removed_all.txt` | everything removed by group testing (4312 paths) |
| `learned.json` | files that were removed, broke something, and came back |
| `deadweight.txt` | 48 files (27 MB) the import checker showed could never load |
| `bootclosure.txt`, `bootdrivers.txt`, `disable_drivers.txt` | the pre-kernel / boot driver set |

## Redoing it for another build

1. Build a bench with `win500 bench`.
2. Run `win500 build` once with the current manifest and look at
   `$WORK/lists/missing.txt`. Fuzzy matching usually covers a cumulative update.
3. If it doesn't boot, attach a kernel debugger (see `kd.sh`) and add what's missing. Then
   run `impcheck.py` on the new list.
4. Run the tour on bench and slim build side by side. Check by hand everything
   `docs/lessons.md` says screenshots can't see.
