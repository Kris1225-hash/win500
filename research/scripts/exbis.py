#!/usr/bin/env python3
# exbis.py ROUND listfile : split list into 8 chunks; worker i gets "all pb7 except chunk i"; wait; report which chunk breaks explorer
import sys,subprocess,os,time
from PIL import Image, ImageChops, ImageStat
rnd,lst=sys.argv[1],sys.argv[2]
allp=[l.strip() for l in open(os.environ.get("ALLP","/root/win500/pb7_removable.txt")) if l.strip()]
cand=[l.strip() for l in open(lst) if l.strip()]
k=8; ch=[cand[i::k] for i in range(k)]
good=Image.open("/mnt/hdd/win500/pt/E-pb7back/2explorer.png").convert("L")
procs=[]
for i,c in enumerate(ch):
    if not c: continue
    cs=set(c); keep=[p for p in allp if p not in cs] if os.environ.get("MODE","except")=="except" else list(c)
    keep=keep+[l.strip() for l in open("/mnt/hdd/win500/hv/dic.txt") if l.strip()]
    f="/mnt/hdd/win500/hv/exb_%s_%d.txt"%(rnd,i); open(f,"w").write("\n".join(keep))
    open(f+".chunk","w").write("\n".join(c))
    env=dict(os.environ,PRECMD="/mnt/hdd/win500/hv/cpold.sh "+f)
    procs.append((i,subprocess.Popen(["/root/win500/ptest.sh",str(980+i),"EXB-%s-%d"%(rnd,i),"/mnt/hdd/win500/hv/empty.txt"],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)))
    time.sleep(3)
for i,p in procs: p.wait()
for i,p in procs:
    d="/mnt/hdd/win500/pt/EXB-%s-%d/"%(rnd,i)
    try:
        sys.path.insert(0,"/mnt/hdd/win500/hv"); from pxdiff import pxchanged
        diff=pxchanged(d+"2explorer.png","/mnt/hdd/win500/pt/E-pb7back/2explorer.png"); st="FULL" if diff<300 else "PARTIAL"
    except Exception as e: st="noshot"; diff=-1
    print(i,st,"%.1f"%diff,len(ch[i]),"files:"," ".join(x.split("/")[-1] for x in ch[i][:12]))
