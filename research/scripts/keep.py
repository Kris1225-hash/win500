import json,re,collections,sys
ino=json.load(open("ino.json"))
DROP=set("""wpr powershell msmpeng.exe msedgewebview2.exe searchhost.exe crossdeviceresume.exe mobsync.exe
svc:InventorySvc svc:WaaSMedicSvc svc:webthreatdefsvc svc:wlidsvc services.exe smss.exe <open-at-end> svc:EventLog svc:FontCache
svc:NetworkService sppsvc.exe svc:ClipSVC wmiprvse.exe svc:Winmgmt <quitinfo> notepad.exe""".split())
DROPPFX=("wpr ","powershell")
# path rules: always drop
DROPPATH=re.compile(r'^/(pagefile|swapfile|hiberfil)|^/windows/(syswow64|winsxs/(?!manifests)|prefetch|logs|softwaredistribution|servicing|microsoft\.net|installer|temp|debug|inf/.*\.pnf$)|/winevt/logs/|/logfiles/|\.etl(\.\d+)?$|/deliveryoptimization/|/catroot2/|/fontcache/|/webcache/|^/program files \(x86\)/|^/programdata/microsoft/windows defender|^/program files/windows defender|^/windows/system32/config/.*(\.log\d?|\.blf|regtrans-ms)$|^/windows/system32/config/(components|bbi|bfs|drivers|elam|userdiff)$|/spp/store/|\.evtx$|^/windows/fonts/|^/boot\.|^/wprtmp',re.I)
KEEPPATH=re.compile(r'^/windows/system32/config/(system|software|sam|security|default)$|^/users/user/ntuser\.dat$',re.I)
keep={}; why=collections.Counter()
for i,(s,w,p) in ino.items():
    pl=p.lower()
    if KEEPPATH.search(pl): keep[i]=(s,p); continue
    if DROPPATH.search(pl): why["droppath"]+=s; continue
    ws=[x for x in w if x not in DROP and not x.startswith(DROPPFX)]
    if ws: keep[i]=(s,p)
    else: why["dropproc"]+=s
tot=sum(s for s,p in keep.values())
print("KEEP %.1f MB in %d files   (dropped: %s)"%(tot/1e6,len(keep),{k:round(v/1e6) for k,v in why.items()}))
g=collections.Counter()
for s,p in keep.values():
    parts=p.strip("/").split("/"); k="/".join(parts[:2 if parts[0]!="Windows" or len(parts)<3 or parts[1]!="System32" else 3])
    if parts[:2]==["Windows","System32"] and len(parts)==3: k="Windows/System32/*"
    g[k]+=s
for k,v in g.most_common(30): print("%8.1f  %s"%(v/1e6,k))
json.dump(sorted(p for s,p in keep.values()),open("keep.json","w"))
