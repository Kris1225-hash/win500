import os,sys,time
root=sys.argv[1]; T=946684800  # 2000-01-01
n=err=0; t0=time.time()
for dp,dns,fns in os.walk(root):
    for f in fns+dns:
        p=os.path.join(dp,f)
        try:
            st=os.lstat(p); os.utime(p,(T,st.st_mtime),follow_symlinks=False); n+=1
        except Exception as e: err+=1
print(n,"stamped",err,"errors",round(time.time()-t0),"s")
