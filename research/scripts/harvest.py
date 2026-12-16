import os,sys
# harvest.py root out.tsv : touched files (atime>2000-01-02); one line per inode, preferring a non-WinSxS path; col4 = all paths
root=sys.argv[1]; out=sys.argv[2]; T=946684800+86400
ino={}; 
for dp,dns,fns in os.walk(root):
    for f in fns:
        p=os.path.join(dp,f)
        try: st=os.lstat(p)
        except: continue
        if st.st_atime>T: ino.setdefault(st.st_ino,[st.st_size,[]])[1].append(p[len(root):])
# second pass not needed for links that weren't stat'ed as touched: atime lives on the inode, so all twins show it
rows=[]
for i,(s,ps) in ino.items():
    ps.sort(key=lambda p:("/WinSxS/" in p, len(p)))
    rows.append((s,ps[0],"|".join(ps[1:])))
rows.sort(reverse=True)
open(out,"w").write("\n".join("%d\t%s\t%s"%r for r in rows))
print(len(rows),"inodes %.1f MB"%(sum(r[0] for r in rows)/1e6))
