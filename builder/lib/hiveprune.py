import hivex,sys,struct
# hiveprune.py hivefile prefix fin.reg  : apply [-key] deletions under prefix with hivex; zero LastReorganizeTime
hf,prefix,reg=sys.argv[1:4]; alias=sys.argv[4] if len(sys.argv)>4 else None  # e.g. CurrentControlSet=ControlSet001
h=hivex.Hivex(hf,write=True)
dels=[]; vals={}; sets={}; cur=None
for l in open(reg,encoding="utf-16"):
    l=l.strip()
    if l.startswith("[-") and l[2:-1].upper().startswith(prefix.upper()+"\\"):
        dels.append(l[2+len(prefix)+1:-1]); cur=None
    elif l.startswith("[") and not l.startswith("[-"):
        k=l[1:-1]; cur=k[len(prefix)+1:] if k.upper().startswith(prefix.upper()+"\\") else None
    elif cur is not None and l.startswith('"') and "=dword:" in l:
        nm,v=l.split("=dword:"); sets.setdefault(cur,{})[nm.strip('"')]=int(v,16)
    elif cur is not None and l.endswith("=-") and l.startswith('"'):
        vals.setdefault(cur,[]).append(l[1:-3].replace('\\\\','\\').replace('\\"','"'))
def find(path):
    if alias:
        a,b=alias.split("="); 
        if path.lower().startswith(a.lower()): path=b+path[len(a):]
    n=h.root()
    for p in path.split("\\"):
        n=h.node_get_child(n,p)
        if n is None: return None
    return n
nd=0
for k in sorted(set(dels),key=len):
    n=find(k)
    if n is not None and n!=h.root():
        h.node_delete_child(n); nd+=1
nv=0
for k,names in vals.items():
    n=find(k)
    if n is None: continue
    names=set(x.lower() for x in names)
    keep=[{"key":h.value_key(v),"t":h.value_type(v)[0],"value":h.value_value(v)[1]} for v in h.node_values(n) if h.value_key(v).lower() not in names]
    nv+=len(h.node_values(n))-len(keep); h.node_set_values(n,keep)
ns=0
for k,d in sets.items():
    n=find(k)
    if n is None: continue
    for nm,v in d.items():
        h.node_set_value(n,{"key":nm,"t":4,"value":struct.pack("<I",v)}); ns+=1
print("set values:",ns)
h.commit(hf)
# zero LastReorganizeTime (0xA8) and fix checksum
import os
if os.environ.get("NOREORG"): print("%s: deleted %d keys, %d values (no reorg)"%(hf.split('/')[-1],nd,nv)); sys.exit(0)
d=bytearray(open(hf,"rb").read()); d[0xA8:0xB0]=b"\0"*8
x=0
for i in range(0,508,4): x^=struct.unpack_from("<I",d,i)[0]
if x==0xFFFFFFFF: x=0xFFFFFFFE
if x==0: x=1
struct.pack_into("<I",d,508,x); open(hf,"wb").write(d)
print("%s: deleted %d keys, %d values"%(hf.split('/')[-1],nd,nv))
