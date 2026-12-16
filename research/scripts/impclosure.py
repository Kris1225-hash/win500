import pefile,sys,os,json
# impclosure.py root listfile -> prints closure of imports (kernel-mode: search drivers, system32)
root=sys.argv[1]; F=json.load(open("fsindex2.json"))["files"]
todo=[l.strip().lower() for l in open(sys.argv[2]) if l.strip()]
seen=set(); missing=set()
def find(name):
    for d in ("/windows/system32/drivers/","/windows/system32/"):
        if d+name in F: return d+name
    return None
while todo:
    p=todo.pop()
    if p in seen: continue
    seen.add(p)
    if p not in F: missing.add(p); continue
    try: pe=pefile.PE(root+F[p][0],fast_load=True); pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT'],pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT']])
    except Exception as e: print("ERR",p,e,file=sys.stderr); continue
    for attr in ("DIRECTORY_ENTRY_IMPORT","DIRECTORY_ENTRY_DELAY_IMPORT"):
        for imp in getattr(pe,attr,[]):
            n=imp.dll.decode().lower()
            if n.startswith(("api-ms-","ext-ms-")): continue
            q=find(n)
            if q: todo.append(q)
            else: missing.add(n)
print("\n".join(sorted(seen)))
print("MISSING:",sorted(missing),file=sys.stderr)
