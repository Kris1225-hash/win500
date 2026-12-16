import os,sys
root,kf,kd=sys.argv[1:4]
keepf={l.strip().lower() for l in open(kf) if l.strip()}
keepd={l.strip().lower() for l in open(kd) if l.strip()}
nf=nd=0
for dp,dns,fns in os.walk(root,topdown=False):
    rel=dp[len(root):]
    for f in fns:
        p=rel+"/"+f
        if p.lower() not in keepf: os.unlink(os.path.join(dp,f)); nf+=1
    for dn in dns:
        full=os.path.join(dp,dn); p=(rel+"/"+dn).lower()
        if os.path.islink(full):
            if p not in keepf: os.unlink(full); nf+=1
        elif p not in keepd:
            try: os.rmdir(full); nd+=1
            except OSError as e: print("rmdir fail",p,e)
print("deleted",nf,"files",nd,"dirs")
