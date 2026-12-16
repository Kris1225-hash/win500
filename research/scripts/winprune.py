#!/usr/bin/env python3
# winprune.py MOUNTPOINT_OR_HIVE : drop SideBySide\Winners entries for assemblies not present in WinSxS\Manifests
import hivex,sys,os,re
a=sys.argv[-1]
hf=a if os.path.isfile(a) else os.path.join(a,"Windows/System32/config/SOFTWARE")
root=os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(hf))))
man=os.path.join(root,"Windows/WinSxS/Manifests")
keep=set()
if os.path.isdir(man):
    for f in os.listdir(man):
        m=re.match(r'^([a-z0-9]+)_(.+?)_([0-9a-f]{16})_[\d.]+_([^_]+)_[0-9a-f]{16}\.manifest$',f.lower())
        if m: keep.add((m.group(2),m.group(3),m.group(4)))
if not keep: keep={("microsoft.windows.common-controls","6595b64144ccf1df","none")}
h=hivex.Hivex(hf,write=True); n=h.root()
for k in "Microsoft\\Windows\\CurrentVersion\\SideBySide\\Winners".split("\\"): n=h.node_get_child(n,k)
kept=0; dl=[]
WPDEL={l.strip().lower() for l in open(os.environ['WP_DEL']) if l.strip()} if os.environ.get('WP_DEL') else None
for c in h.node_children(n):
    nm=h.node_name(c).lower()
    m=re.match(r'^([a-z0-9]+)_(.+?)_([0-9a-f]{16})_([^_]+)_[0-9a-f]{16}$',nm)
    if m and (m.group(2),m.group(3),m.group(4)) in keep: kept+=1; continue
    if WPDEL is not None and nm not in WPDEL: continue
    dl.append(c)
for c in dl: h.node_delete_child(c)
h.commit(None)
print("winprune: kept",kept,"deleted",len(dl),"keepset",len(keep))
import struct
d=bytearray(open(hf,"rb").read()); d[0xA8:0xB0]=b"\0"*8
x=0
for i in range(0,508,4): x^=struct.unpack_from("<I",d,i)[0]
if x==0xFFFFFFFF: x=0xFFFFFFFE
if x==0: x=1
struct.pack_into("<I",d,508,x); open(hf,"wb").write(d)
