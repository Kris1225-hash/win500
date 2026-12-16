import os,sys,json
root=sys.argv[1]; idx={}; dirs={}
for dp,dns,fns in os.walk(root):
    rel=dp[len(root):] or "/"
    dirs[rel.lower()]=rel
    for f in fns:
        p=os.path.join(dp,f)
        try: st=os.lstat(p)
        except: continue
        idx[p[len(root):].lower()]=[p[len(root):],st.st_size,st.st_ino,st.st_nlink]
    for dn in dns:
        p=os.path.join(dp,dn)
        if os.path.islink(p): idx[p[len(root):].lower()]=[p[len(root):],0,os.lstat(p).st_ino,1]  # junctions
json.dump({"files":idx,"dirs":dirs},open(sys.argv[2],"w")); print(len(idx),"files",len(dirs),"dirs")
