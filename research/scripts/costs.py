import json,re,collections,sys
d=json.load(open("trace3.json")); idx=json.load(open("fsindex.json"))
def short(c):
    c=c.strip('"')
    m=re.search(r'([^\\/"]+\.exe)',c,re.I); exe=m.group(1).lower() if m else (c[:20] or "?")
    if exe=="svchost.exe":
        s=re.search(r'-s (\S+)',c) or re.search(r'-k (\S+)',c); exe="svc:"+(s.group(1) if s else "?")
    if c.startswith("pid") or c=="": exe="<rundown>"
    if c.startswith("/QuitInfo"): exe="<quitinfo>"
    return exe
files=collections.defaultdict(set)
for kind in ("img","fio"):
    for p,who in d[kind].items():
        if p not in idx: continue
        w={short(x) for x in who}
        if kind=="fio" and len(w)>1: w.discard("<rundown>")
        if kind=="fio" and w=={"<rundown>"}: w={"<open-at-end>"}
        files[p]|=w
# dedupe by inode
ino={}
for p,w in files.items():
    path,size,i=idx[p]
    if i in ino: ino[i][1]|=w
    else: ino[i]=[size,set(w),path]
excl=collections.Counter(); anyc=collections.Counter()
for i,(s,w,p) in ino.items():
    if len(w)==1: excl[next(iter(w))]+=s
    for x in w: anyc[x]+=s
tot=sum(v[0] for v in ino.values())
print("total touched (existing, deduped): %.1f MB in %d files"%(tot/1e6,len(ino)))
for k,v in excl.most_common(60): print("%8.1f MB exclusive  %8.1f any  %s"%(v/1e6,anyc[k]/1e6,k))
json.dump({str(i):[s,sorted(w),p] for i,(s,w,p) in ino.items()},open("ino.json","w"))
