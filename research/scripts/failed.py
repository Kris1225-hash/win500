import sys,re,csv,json,collections
# failed.py trace.csv -> missing.json : files opened-but-failed on slim build that exist on bench
F=json.load(open("fsindex2.json"))["files"]; D=json.load(open("fsindex2.json"))["dirs"]
keep={l.strip().lower() for l in open(sys.argv[2] if len(sys.argv)>2 else "keep_files.txt")}
sel=re.compile(r'^\s*(Process|FileIo|Image),\s*(Start|DCStart|Create|OperationEnd|Load)\b')
pname={}; pend={}; miss=collections.defaultdict(set); ok=0
def norm(p):
    q=p.replace("\\","/").lower()
    for pre,rep in (("/systemroot/","/windows/"),("/device/harddiskvolume2/","/"),("/device/harddiskvolume3/","/"),("/??/c:/","/"),("c:/","/")):
        if q.startswith(pre): return rep+q[len(pre):]
    return None
for l in open(sys.argv[1],errors="replace"):
    m=sel.match(l)
    if not m: continue
    r=next(csv.reader([l],skipinitialspace=True)); ev,op=m.groups()
    if ev=="Process":
        try: pname[int(r[20],16)]=r[28][:80]
        except: pass
    elif ev=="FileIo" and op=="Create":
        pend[r[19]]=(int(r[9],16),r[-1])
    elif ev=="FileIo" and op=="OperationEnd":
        x=pend.pop(r[19],None)
        if not x: continue
        st=int(r[21]) & 0xffffffff
        if st in (0xC0000034,0xC000003A):  # NAME_NOT_FOUND, PATH_NOT_FOUND
            p=norm(x[1])
            if p and (p in F or p in D) and p not in keep:
                miss[p].add(pname.get(x[0],"pid%d"%x[0]))
out={p:sorted(w) for p,w in miss.items()}
json.dump(out,open("missing.json","w"),indent=0)
for p in sorted(out, key=lambda p:-(F[p][1] if p in F else 0)):
    print("%7.2f %-90s %s"%((F[p][1] if p in F else 0)/1e6,p[:90],",".join(x.split("\\")[-1][:25] for x in out[p][:3])))
print(len(out),"missing")
