#!/usr/bin/env python3
# curslim.py DIR_OR_MOUNT : shrink .cur/.ani in Windows/Cursors to the 32x32 (closest) image only, in place
import sys,os,struct
a=sys.argv[-1]; d=a if a.lower().endswith("cursors") else os.path.join(a,"Windows/Cursors")
def slim_ico(b):
    rsv,typ,cnt=struct.unpack_from("<HHH",b,0)
    if rsv!=0 or typ not in (1,2) or cnt<2: return b
    ents=[]
    for i in range(cnt):
        w,h,cc,r,p1,p2,sz,off=struct.unpack_from("<BBBBHHII",b,6+16*i)
        ents.append(((w or 256),(h or 256),cc,r,p1,p2,sz,off))
    best=min(ents,key=lambda e:(abs(e[0]-32),-e[0]))
    w,h,cc,r,p1,p2,sz,off=best
    hdr=struct.pack("<HHH",0,typ,1)+struct.pack("<BBBBHHII",w&255,h&255,cc,r,p1,p2,sz,22)
    return hdr+b[off:off+sz]
def slim_ani(b):
    if b[:4]!=b"RIFF" or b[8:12]!=b"ACON": return b
    out=b""; i=12
    while i+8<=len(b):
        cid=b[i:i+4]; cl=struct.unpack_from("<I",b,i+4)[0]; body=b[i+8:i+8+cl]
        if cid==b"LIST" and body[:4]==b"fram":
            nb=b"fram"; j=4
            while j+8<=len(body):
                sid=body[j:j+4]; sl=struct.unpack_from("<I",body,j+4)[0]; sb=body[j+8:j+8+sl]
                if sid==b"icon": sb=slim_ico(sb)
                nb+=sid+struct.pack("<I",len(sb))+sb+(b"\0" if len(sb)&1 else b"")
                j+=8+sl+(sl&1)
            body=nb
        out+=cid+struct.pack("<I",len(body))+body+(b"\0" if len(body)&1 else b"")
        i+=8+cl+(cl&1)
    return b"RIFF"+struct.pack("<I",len(out)+4)+b"ACON"+out
t0=t1=0
for f in os.listdir(d):
    p=os.path.join(d,f); b=open(p,"rb").read(); fl=f.lower()
    nb=slim_ani(b) if fl.endswith(".ani") else slim_ico(b) if fl.endswith(".cur") else b
    t0+=len(b); t1+=len(nb)
    if nb!=b: open(p,"wb").write(nb)
print("curslim: %d -> %d bytes"%(t0,t1))
