import pefile,sys,json
# uclosure.py root exe... : user-mode import closure (system32), prints paths not in keep_files.txt
root=sys.argv[1]; F=json.load(open("fsindex2.json"))["files"]
keep={l.strip().lower() for l in open("keep_files.txt")}
todo=["/windows/system32/"+x.lower() for x in sys.argv[2:]]; seen=set(); miss=set()
while todo:
    p=todo.pop()
    if p in seen: continue
    seen.add(p)
    if p not in F: miss.add(p); continue
    try:
        pe=pefile.PE(root+F[p][0],fast_load=True); pe.parse_data_directories(directories=[1,13])
    except Exception as e: continue
    for attr in ("DIRECTORY_ENTRY_IMPORT","DIRECTORY_ENTRY_DELAY_IMPORT"):
        for imp in getattr(pe,attr,[]):
            n=imp.dll.decode().lower()
            if n.startswith(("api-ms-","ext-ms-")): continue
            todo.append("/windows/system32/"+n)
new=sorted(p for p in seen if p in F and p not in keep)
print("\n".join(new)); print("missing:",sorted(miss),file=sys.stderr)
print("new bytes %.1f MB"%(sum(F[p][1] for p in new)/1e6),file=sys.stderr)
