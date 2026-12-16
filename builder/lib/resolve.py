#!/usr/bin/env python3
"""resolve.py BENCH_ROOT MANIFEST_DIR USER OUTDIR

Map the win500 manifest (a whitelist of paths, recorded on build 26200.6584)
onto a mounted bench volume.

  1. exact match, case-insensitive
  2. version/hash-insensitive match for WinSxS component names and
     DriverStore package folders (so a slightly different build still maps)
  3. everything else that is missing gets reported (runtime caches, per-machine
     GUID-named files, ... are expected to be missing on a fresh bench)

writes OUTDIR/keep_final.txt  (final image file list, no catalogs yet)
       OUTDIR/keep_build.txt  (final + build-only boot drivers)
       OUTDIR/keep_dirs.txt   (directories that must survive the prune)
       OUTDIR/missing.txt     (manifest entries with no match)
"""
import os, re, sys, collections

root, mdir, user, out = sys.argv[1:5]

import hivex
def user_sid():
    """SID of USER, from the bench's ProfileList (manifest paths are templated with {SID})"""
    h = hivex.Hivex(os.path.join(root, "Windows/System32/config/SOFTWARE")); n = h.root()
    for k in ("Microsoft", "Windows NT", "CurrentVersion", "ProfileList"): n = h.node_get_child(n, k)
    for c in h.node_children(n):
        for v in h.node_values(c):
            if h.value_key(v) == "ProfileImagePath":
                try: ip = h.value_string(v)
                except Exception: continue
                if ip.lower().rstrip("\\").endswith("\\users\\" + user.lower()): return h.node_name(c)
    sys.exit("resolve: no profile for user %r on the bench" % user)
SID = user_sid()

def load(name):
    p = os.path.join(mdir, name)
    return [l.rstrip("\n").replace("{USER}", user).replace("{SID}", SID) for l in open(p, encoding="utf-8") if l.strip()]

SXS = re.compile(r'_([0-9a-f]{16})_(\d+\.\d+\.\d+\.\d+)_([a-z0-9-]+)_([0-9a-f]{16})')
INF = re.compile(r'(\.inf_[a-z0-9]+_)[0-9a-f]{16}')
APPX = re.compile(r'(/windowsapps/[^/_]+)_\d+(\.\d+){3}_([a-z0-9]+)_')   # appx package folders: name_version_arch_..._publisherid
MGUID = re.compile(r'(/[0-9a-f]{32})_[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$')   # crypto key files: <container hash>_<machine guid>
def fuzz(p):
    p = p.lower()
    p = SXS.sub(r'_\1_*_\3_*', p)
    p = MGUID.sub(r'\1_*', p)
    p = APPX.sub(r'\1_*_\3_', p)
    return INF.sub(r'\1*', p)

# --- index the bench (files, junctions, dirs)
files, dirs = {}, {}
for dp, dns, fns in os.walk(root):
    rel = dp[len(root):] or "/"
    dirs[rel.lower()] = rel
    for f in fns:
        p = os.path.join(dp, f)[len(root):]
        files[p.lower()] = p
    for d in dns:
        full = os.path.join(dp, d)
        if os.path.islink(full):            # NTFS junctions show up as symlinks under ntfs-3g
            files[full[len(root):].lower()] = full[len(root):]
ffuzz, dfuzz = collections.defaultdict(list), collections.defaultdict(list)
for k, v in files.items(): ffuzz[fuzz(k)].append(v)
for k, v in dirs.items(): dfuzz[fuzz(k)].append(v)

stats = collections.Counter(); missing = []
def resolve(p, idx, fidx):
    k = p.lower()
    if k in idx: stats["exact"] += 1; return idx[k]
    c = fidx.get(fuzz(k), [])
    if len(c) == 1: stats["fuzzy"] += 1; return c[0]
    stats["missing"] += 1; missing.append(p); return None

def resolve_list(lst, idx, fidx):
    res, seen = [], set()
    for p in lst:
        r = resolve(p, idx, fidx)
        if r and r.lower() not in seen: seen.add(r.lower()); res.append(r)
    return res

final = resolve_list(load("keep-final.txt"), files, ffuzz)
# whole trees: the guest agent (needed during finalize, whatever virtio-win version installed it)
# and per-machine key material whose file names are random GUIDs (DPAPI master keys, vaults, ...)
seen = {p.lower() for p in final}
trees = [t.lower().rstrip("/") + "/" for t in load("keep-trees.txt")]
for k, v in sorted(files.items()):
    if any(k.startswith(t) for t in trees) and k not in seen: final.append(v); seen.add(k); stats["trees"] += 1
extra = [p for p in resolve_list(load("keep-build-extra.txt"), files, ffuzz) if p.lower() not in seen]
build = final + extra

kd = set()
for p in build:
    q = os.path.dirname(p)
    while q not in ("", "/"): kd.add(q.lower()); q = os.path.dirname(q)
for d in load("keep-dirs.txt"):
    k = d.lower()
    if k in dirs: kd.add(k)
    else:
        c = dfuzz.get(fuzz(k), [])
        if len(c) == 1: kd.add(c[0].lower())

os.makedirs(out, exist_ok=True)
open(os.path.join(out, "keep_final.txt"), "w").write("\n".join(final) + "\n")
open(os.path.join(out, "keep_build.txt"), "w").write("\n".join(build) + "\n")
open(os.path.join(out, "keep_dirs.txt"), "w").write("\n".join(dirs[d] for d in sorted(kd) if d in dirs) + "\n")
open(os.path.join(out, "missing.txt"), "w").write("\n".join(missing) + "\n")
print("user %s sid %s" % (user, SID))
print("bench: %d files, %d dirs | manifest: %d exact, %d fuzzy, %d missing, +%d from keep-trees | final %d, build %d, dirs %d"
      % (len(files), len(dirs), stats["exact"], stats["fuzzy"], stats["missing"], stats["trees"], len(final), len(build), len(kd)))
