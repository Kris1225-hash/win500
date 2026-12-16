import json,os,sys,subprocess
# mkfinal.py TAG : final/build lists = v4 lists minus removed_all, catalogs recomputed, dirs from ancestors
tag=sys.argv[1]; W="/root/win500"
F=json.load(open(W+"/fsindex2.json"))["files"]; D=json.load(open(W+"/fsindex2.json"))["dirs"]
rm={l.strip().lower() for l in open(W+"/removed_all.txt") if l.strip()}
def load(f): return [l.strip() for l in open(f) if l.strip()]
fin=[p for p in load(W+"/keep_final_v4.txt") if p.lower() not in rm and "/catroot/" not in p.lower() and os.path.exists("/mnt/w5"+p)]
L=json.load(open(W+"/learned.json"))
have={p.lower() for p in fin}
for p in L:
    if p.lower() not in have and p.lower() in F and os.path.exists("/mnt/w5"+F[p.lower()][0]) and "/catroot/" not in p.lower():
        fin.append(F[p.lower()][0]); have.add(p.lower())
bonly=[p for p in load(W+"/keep_build_v4.txt") if p.lower() not in {x.lower() for x in load(W+"/keep_final_v4.txt")} and "/catroot/" not in p.lower()]
build=fin+bonly
def cats(lst,out):
    open("/tmp/w500/cl.txt","w").write("\n".join(lst))
    r=subprocess.run(["python3",W+"/cathash.py","/mnt/w5","/tmp/w500/cl.txt"],capture_output=True,text=True)
    c=[l for l in r.stdout.splitlines() if l.strip()]; open(out,"w").write("\n".join(c)); print(r.stderr.strip().splitlines()[-1]); return c
cf=cats(fin,W+"/cats_%s_final.txt"%tag); cb=cats(build,W+"/cats_%s_build.txt"%tag)
pre="/Windows/System32/CatRoot/{F750E6C3-38EE-11D1-85E5-00C04FC295EE}/"
fin+= [pre+c for c in cf]; build+=[pre+c for c in cb]
open(W+"/keep_final_%s.txt"%tag,"w").write("\n".join(fin)); open(W+"/keep_files.txt","w").write("\n".join(build))
dirs=set(); 
for p in build:
    q=os.path.dirname(p)
    while q not in ("","/"): dirs.add(q.lower()); q=os.path.dirname(q)
olddirs={l.strip().lower() for l in open(W+"/keep_dirs.txt") if l.strip()}
dirs|={d for d in olddirs if not any(d.startswith(x) for x in ("/windows/systemapps/microsoftwindows.client.photon","/windows/immersivecontrolpanel"))}
open(W+"/keep_dirs.txt","w").write("\n".join(D[d] for d in sorted(dirs) if d in D))
open(W+"/keep_build_%s.txt"%tag,"w").write("\n".join(build))
seen=set(); tot=0
for p in fin:
    k=p.lower()
    if k in F and F[k][2] not in seen: seen.add(F[k][2]); tot+=F[k][1]
print("final %d files %.1f MB raw (pre-mun/hive savings); build %d files"%(len(fin),tot/1e6,len(build)))
