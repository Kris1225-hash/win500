import pefile,os,sys,collections
W="/root/win500"; root="/mnt/w5b"
fin=[l.strip() for l in open(sys.argv[1]) if l.strip()]
have={os.path.basename(p).lower() for p in fin}
dirs={}
miss=collections.defaultdict(set); dmiss=collections.defaultdict(set)
for p in fin:
    if not p.lower().endswith((".dll",".exe",".sys",".cpl",".drv",".ocx")): continue
    f=root+p
    if not os.path.isfile(f): continue
    try:
        pe=pefile.PE(f,fast_load=True); pe.parse_data_directories(directories=[1,13])
    except Exception: continue
    for attr,dst in (("DIRECTORY_ENTRY_IMPORT",miss),("DIRECTORY_ENTRY_DELAY_IMPORT",dmiss)):
        for e in getattr(pe,attr,[]) or []:
            m=e.dll.decode(errors="ignore").lower()
            if m.startswith(("api-ms-","ext-ms-")) or m in have: continue
            if m in ("ntoskrnl.exe","hal.dll","kdcom.dll"): continue
            dst[m].add(os.path.basename(p))
print("== STATIC imports missing (binary won't load):")
for m,u in sorted(miss.items(),key=lambda x:-len(x[1])): print("  %-28s <- %s"%(m," ".join(sorted(u)[:10])+(" ..." if len(u)>10 else "")))
print("== delay imports missing:",len(dmiss))
