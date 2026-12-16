import json,re,collections,sys,os
# build_keep.py  -> keep_files.txt keep_dirs.txt   (uses trace3.json, fsindex2.json, drop config below)
d=json.load(open("trace3.json")); fx=json.load(open("fsindex2.json")); F=fx["files"]; D=fx["dirs"]
cfg=json.load(open(sys.argv[1])) if len(sys.argv)>1 else {}
DROP=set(cfg.get("drop_procs",[])); EXTRA_DROP=[re.compile(x,re.I) for x in cfg.get("drop_paths",[])]
FORCE=[re.compile(x,re.I) for x in cfg.get("force_paths",[])]
def short(c):
    c=c.strip('"')
    if c=="KERNEL": return "KERNEL"
    m=re.search(r'([^\\/"]+\.exe)',c,re.I); exe=m.group(1).lower() if m else (c[:20] or "?")
    if exe=="svchost.exe":
        s=re.search(r'-s (\S+)',c) or re.search(r'-k (\S+)',c); exe="svc:"+(s.group(1) if s else "?")
    if c.startswith("pid") or c=="": exe="<unknown>"
    if c.startswith("/QuitInfo"): exe="<quitinfo>"
    if c.startswith(("wpr ","powershell")): exe="<mine>"
    return exe
DROPPATH=re.compile(r'^/(pagefile|swapfile|hiberfil|dumpstack)|^/windows/(syswow64|prefetch|logs|softwaredistribution|servicing|microsoft\.net|installer|temp|debug)/|/winevt/logs/|/logfiles/|\.etl(\.\d+)?$|/deliveryoptimization/|/catroot2/|/fontcache/|/webcache/|^/program files \(x86\)/|windows defender|^/windows/system32/config/.*(\.blf|regtrans-ms)$|^/windows/system32/config/(components|regback|journal|txr)|/spp/store/|\.evtx$|^/boot\.(etl|csv)|^/wprtmp|^/tracerpt|/inf/.*\.pnf$|/sru/|/wdi/',re.I)
consumers=collections.defaultdict(set)
FIOONLY=set(cfg.get("drop_fio_only",[]))
for kind in ("img","fio"):
    for p,who in d[kind].items():
        if p in F:
            w={short(x) for x in who}
            if kind=="fio": w-=FIOONLY
            else: w={("img:"+x if x in FIOONLY else x) for x in w}
            consumers[p]|=w
byino=collections.defaultdict(list)
for p in consumers: byino[F[p][2]].append(p)
keep=set()
for i,ps in byino.items():
    ws=set().union(*(consumers[p] for p in ps))-DROP-{"<mine>"}
    if not ws: continue
    ok=[p for p in ps if not DROPPATH.search(p) and not any(r.search(p) for r in EXTRA_DROP)]
    nonsxs=[p for p in ok if "/winsxs/" not in p or "/winsxs/manifests/" in p]
    ok=nonsxs or ok
    keep|=set(ok)
# always: hives (+logs while they may hold unreconciled data)
for p in F:
    if re.search(r'^/windows/system32/config/(system|software|sam|security|default|drivers|elam|bbi|bfs)(\.log1|\.log2)?$',p) or \
       re.search(r'^/users/user/(ntuser\.dat|appdata/local/microsoft/windows/usrclass\.dat)(\.log1|\.log2)?$',p,re.I) or \
       any(r.search(p) for r in FORCE):
        keep.add(p)
keep={p for p in keep if not any(r.search(p) for r in EXTRA_DROP)}
for x in cfg.get("extra_files",[])+json.load(open("learned.json")):
    if x in F: keep.add(x)
if cfg.get("cats_file"):
    keep={p for p in keep if "/catroot/" not in p}
    if os.path.exists(cfg["cats_file"]):
        for c in open(cfg["cats_file"]):
            c=c.strip().lower()
            if c: keep.add("/windows/system32/catroot/{f750e6c3-38ee-11d1-85e5-00c04fc295ee}/"+c)
dirs=set()
for p in keep:
    q=os.path.dirname(p)
    while q not in ("","/"): dirs.add(q); q=os.path.dirname(q)
MUST=["/windows/temp","/users/user/appdata/local/temp","/windows/system32/winevt/logs","/windows/logs","/windows/system32/logfiles",
      "/windows/serviceprofiles/localservice/appdata/local","/windows/serviceprofiles/networkservice/appdata/local","/programdata",
      "/users/public","/windows/system32/config/systemprofile/appdata/local","/windows/system32/tasks","/windows/inf","/windows/system32/driverstore/filerepository",
      "/windows/system32/spool/printers","/users/user/desktop","/users/user/documents","/users/user/downloads"]
for p in list(D)+[]:
    if p in d["fio"] and not DROPPATH.search(p+"/") : dirs.add(p)
MUST+=cfg.get("must_dirs",[])
for m in MUST:
    q=m
    while q not in ("","/"): dirs.add(q); q=os.path.dirname(q)
dirs={x for x in dirs if x in D}
tot=sum(F[p][1] for p in {F[p][2]:p for p in keep}.values())
open("keep_files.txt","w").write("\n".join(sorted(F[p][0] for p in keep)))
open("keep_dirs.txt","w").write("\n".join(sorted(D[x] for x in dirs)))
print("files %d  dirs %d  unique bytes %.1f MB"%(len(keep),len(dirs),tot/1e6))
