import sys,re,csv,collections,json
img=collections.defaultdict(set); fio=collections.defaultdict(set); pname={4:"System",0:"KERNEL"}
sel=re.compile(r'^\s*(Process|Image|FileIo),\s*(Start|DCStart|DCEnd|Load|Create|FileCreate|FileRundown)\b')
def norm(p):
    q=p.replace("\\","/"); ql=q.lower()
    for pre,rep in (("/systemroot/","/windows/"),("/device/harddiskvolume3/","/"),("/??/c:/","/"),("c:/","/")):
        if ql.startswith(pre): return rep+ql[len(pre):]
    return None
with open(sys.argv[1],errors="replace") as f:
    for l in f:
        m=sel.match(l)
        if not m: continue
        r=next(csv.reader([l],skipinitialspace=True))
        ev,op=m.group(1),m.group(2)
        if ev=="Process":
            try: pid=int(r[20],16); pname[pid]=r[28].strip() if pid else "KERNEL"
            except Exception: pass
            continue
        try: pid=int(r[21]) if ev=="Image" else int(r[9],16)
        except: pid=-1
        p=norm(r[-1].strip())
        if not p: continue
        who=pname.get(pid,"pid%d"%pid)
        (img if ev=="Image" else fio)[p].add(who)
json.dump({"img":{k:sorted(v) for k,v in img.items()},"fio":{k:sorted(v) for k,v in fio.items()},"pname":pname},open(sys.argv[2] if len(sys.argv)>2 else "trace3.json","w"))
print(len(img),"images",len(fio),"files",len(pname),"pids")
