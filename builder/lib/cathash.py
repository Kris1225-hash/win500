import os,sys,json,hashlib,struct,re,collections
# cathash.py root keep_files.txt -> needed catalogs list
root=sys.argv[1]; keep=[l.strip() for l in open(sys.argv[2]) if l.strip()]
catdir=root+"/Windows/System32/CatRoot/{F750E6C3-38EE-11D1-85E5-00C04FC295EE}"
def authhashes(path):
    d=open(path,"rb").read(); out=set()
    out.add(hashlib.sha1(d).digest()); out.add(hashlib.sha256(d).digest())
    try:
        if d[:2]!=b"MZ": return out
        pe=struct.unpack_from("<I",d,0x3c)[0]
        if d[pe:pe+4]!=b"PE\0\0": return out
        opt=pe+24; magic=struct.unpack_from("<H",d,opt)[0]
        ck=opt+64; dd=opt+(112 if magic==0x20b else 96); sec=dd+8*4
        coff,csize=struct.unpack_from("<II",d,sec)
        end=coff if coff and coff+csize<=len(d) else len(d)
        b=d[:ck]+d[ck+4:sec]+d[sec+8:end]
        out.add(hashlib.sha1(b).digest()); out.add(hashlib.sha256(b).digest())
    except Exception: pass
    return out
# index catalogs
idx=collections.defaultdict(set); cats=os.listdir(catdir)
pat=re.compile(rb'\x04(\x14|\x20)')
for c in cats:
    p=os.path.join(catdir,c)
    if os.path.islink(p): continue
    data=open(p,"rb").read()
    for m in pat.finditer(data):
        L=m.group(1)[0]; h=data[m.end():m.end()+L]
        if len(h)==L: idx[h].add(c)
need=collections.Counter(); unmatched=0; files=0; fmap={}
for k in keep:
    p=root+k
    if not os.path.isfile(p) or os.path.islink(p) or "/catroot/" in k.lower(): continue
    if not re.search(r'\.(dll|exe|sys|efi|ocx|cpl|drv|mui|winmd|ax|tlb|mun)$',k,re.I): continue
    files+=1; hit=set()
    for h in authhashes(p): hit|=idx.get(h,set())
    if not hit: unmatched+=1
    else: fmap[k]=hit
    for c in hit: need[c]+=1
# greedy weighted set cover
csz={c:os.path.getsize(os.path.join(catdir,c)) for c in need}
left={k:set(v) for k,v in fmap.items()}; chosen=set()
while left:
    cov=collections.Counter()
    for k,v in left.items():
        for c in v: cov[c]+=1
    best=max(cov,key=lambda c:cov[c]/(csz[c]+2000))
    chosen.add(best); left={k:v for k,v in left.items() if best not in v}
need=collections.Counter({c:1 for c in chosen})
print("files",files,"unmatched",unmatched,"catalogs needed",len(need),"of",len(cats),file=sys.stderr)
sz=sum(os.path.getsize(os.path.join(catdir,c)) for c in need)
print("needed catalog bytes %.1f MB"%(sz/1e6),file=sys.stderr)
print("\n".join(sorted(need)))
