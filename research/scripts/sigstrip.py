#!/usr/bin/env python3
# sigstrip.py mountroot catdir_cats_list  -- strip embedded Authenticode cert tables from PE files
# whose Authenticode hash is present in one of the kept catalogs (so verification still works via catalog)
import os,sys,struct,hashlib,re
root,catlist=sys.argv[1],sys.argv[2]
catdir=root+"/Windows/System32/CatRoot/{F750E6C3-38EE-11D1-85E5-00C04FC295EE}"
hashes=set(); pat=re.compile(rb'\x04(\x14|\x20)')
for c in open(catlist):
    c=c.strip()
    if not c: continue
    p=os.path.join(catdir,c)
    if not os.path.exists(p):
        m=[x for x in os.listdir(catdir) if x.lower()==c.lower()]
        if not m: continue
        p=os.path.join(catdir,m[0])
    d=open(p,"rb").read()
    for m in pat.finditer(d):
        L=m.group(1)[0]; hashes.add(d[m.end():m.end()+L])
def pe_info(d):
    if d[:2]!=b"MZ": return None
    pe=struct.unpack_from("<I",d,0x3c)[0]
    if d[pe:pe+4]!=b"PE\0\0": return None
    opt=pe+24; magic=struct.unpack_from("<H",d,opt)[0]
    ck=opt+64; sec=opt+(112 if magic==0x20b else 96)+8*4
    coff,csize=struct.unpack_from("<II",d,sec)
    return ck,sec,coff,csize
def checksum(d,ckoff):
    s=0; n=len(d)
    for i in range(0,n-n%4,4):
        if i==ckoff: continue
        s+=struct.unpack_from("<I",d,i)[0]; s=(s&0xffffffff)+(s>>32)
    if n%4: s+=int.from_bytes(d[n-n%4:]+b"\0"*(4-n%4),"little"); s=(s&0xffffffff)+(s>>32)
    s=(s&0xffff)+(s>>16); s=(s+(s>>16))&0xffff
    return s+n
bootset={l.strip().lower() for l in open("/root/win500/bootclosure.txt") if l.strip()}
saved=0; nfiles=0; skipped=0
for dp,dns,fns in os.walk(root):
    if "/CatRoot" in dp: continue
    for f in fns:
        if not re.search(r'\.(dll|exe|sys|cpl|ocx|drv|winmd|ax|tlb)$',f,re.I): continue
        if re.match(r'(?i)(ntoskrnl\.exe|hal\.dll|ci\.dll|kd\w*\.dll|bootvid\.dll|mcupdate_\w+\.dll|apisetschema\.dll|winload\.\w+|tcbloader\.dll|securekernel\w*\.exe|skci\.dll|pshed\.dll|symcryptk\.dll)$',f): continue
        p=os.path.join(dp,f)
        if os.path.islink(p): continue
        if p[len(root):].lower() in bootset: skipped+=1; continue
        d=open(p,"rb").read()
        try: info=pe_info(d)
        except Exception: info=None
        if not info: continue
        ck,sec,coff,csize=info
        if not coff or not csize or coff+csize!=len(d) and coff+csize>len(d): continue
        if coff+csize < len(d)-8: skipped+=1; continue   # data after cert table: leave alone
        b=d[:ck]+d[ck+4:sec]+d[sec+8:coff]
        if hashlib.sha256(b).digest() not in hashes and hashlib.sha1(b).digest() not in hashes:
            skipped+=1; continue
        nd=bytearray(d[:coff]); struct.pack_into("<II",nd,sec,0,0)
        struct.pack_into("<I",nd,ck,checksum(bytes(nd),ck))
        with open(p,"r+b") as fh: fh.write(nd); fh.truncate()
        saved+=len(d)-len(nd); nfiles+=1
print("sigstrip: %d files stripped, %.1f MB saved, %d left signed"%(nfiles,saved/1e6,skipped))
