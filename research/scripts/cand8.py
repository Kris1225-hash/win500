import json,os,glob
W="/root/win500"
F=json.load(open(W+"/fsindex2.json"))["files"]
fin=[l.strip() for l in open("/mnt/hdd/win500/hv/fin_est.txt") if l.strip()]
tested=set()
for f in glob.glob(W+"/phaseB*.txt"):
    for l in open(f):
        for x in l.strip().split("\t"):
            if x: tested.add(x.lower())
boot={l.strip().lower() for f in ("bootclosure.txt","bootdrivers.txt") for l in open(W+"/"+f) if l.strip()}
pb1need={l.strip().lower() for l in open("/mnt/hdd/win500/gt/PB1/needed.txt") if l.strip()}
un=[];t=0
for p in fin:
    k=p.lower()
    if k in tested or k in boot or "/catroot/" in k or "/config/" in k: continue
    s=F[k][1] if k in F else 0
    if s<60000: continue
    un.append((s,p)); t+=s
un.sort(reverse=True)
print("never tested >=60KB, not boot closure:",len(un),"%.1f MB"%(t/1e6))
for s,p in un[:150]: print("%6.2f %s"%(s/1e6,p))
pb=[(F[k][1],k) for k in pb1need if k in {x.lower() for x in fin}]
print("PB1-needed still in set:",len(pb),"%.1f MB"%(sum(s for s,_ in pb)/1e6))
