#!/usr/bin/env python3
# munslim.py in.mun out.mun [maxsize]  -- shrink icon resources in a resource-only PE:
#   keep icon images <= maxsize px (default 48), re-encode as PNG, rebuild .rsrc
import pefile,struct,sys,io
from PIL import Image
src,dst=sys.argv[1],sys.argv[2]; MAX=int(sys.argv[3]) if len(sys.argv)>3 else 48
pe=pefile.PE(src); data=open(src,"rb").read()
RT_ICON,RT_GROUP_ICON=3,14
# --- collect resource tree as nested dict {type:{name:{lang:bytes}}}
def key(e): return e.id if e.id is not None else str(e.name)
tree={}
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    for n in t.directory.entries:
        for l in n.directory.entries:
            d=pe.get_data(l.data.struct.OffsetToData,l.data.struct.Size)
            tree.setdefault(key(t),{}).setdefault(key(n),{})[key(l)]=(d,l.data.struct.CodePage)
icons=tree.get(RT_ICON,{}); groups=tree.get(RT_GROUP_ICON,{})
def icon_to_png(blob,w,h):
    if blob[:8]==b"\x89PNG\r\n\x1a\n":
        im=Image.open(io.BytesIO(blob))
    else:
        # wrap DIB into a .ico container so PIL can decode it
        hdr=struct.pack("<HHH",0,1,1)+struct.pack("<BBBBHHII",w%256,h%256,0,0,1,32,len(blob),22)
        im=Image.open(io.BytesIO(hdr+blob)); im.load()
        im=im.convert("RGBA")
    if im.size!=(w or 256,h or 256): im=im.resize((w or 256,h or 256))
    b=io.BytesIO(); im.save(b,"PNG",optimize=True); return b.getvalue()
used=set(); newicons={}
for gname,langs in groups.items():
    for lang,(gd,cp) in list(langs.items()):
        res,typ,cnt=struct.unpack_from("<HHH",gd,0); ents=[]
        for i in range(cnt):
            w,h,cc,r,pl,bc,sz,iid=struct.unpack_from("<BBBBHHIH",gd,6+i*14)
            ents.append([w,h,cc,r,pl,bc,sz,iid])
        keepents=[e for e in ents if (e[0] or 256)<=MAX] or sorted(ents,key=lambda e:(e[0] or 256))[:1]
        out=[]
        for e in keepents:
            iid=e[7]
            if iid not in icons: continue
            lg=next(iter(icons[iid]))
            if iid not in newicons:
                blob=icons[iid][lg][0]
                try:
                    png=icon_to_png(blob,e[0],e[1])
                    newicons[iid]=(png if len(png)<len(blob) else blob)
                except Exception as ex:
                    newicons[iid]=blob
            e[6]=len(newicons[iid]); out.append(e)
        g=struct.pack("<HHH",0,1,len(out))+b"".join(struct.pack("<BBBBHHIH",*e) for e in out)
        groups[gname][lang]=(g,cp)
# replace RT_ICON with kept/re-encoded ones only
newtree={}
for t,names in tree.items():
    if t==RT_ICON:
        newtree[t]={iid:{next(iter(icons[iid])):(blob,icons[iid][next(iter(icons[iid]))][1])} for iid,blob in newicons.items()}
    else: newtree[t]=names
# --- serialize resource section at given RVA
def build_rsrc(tree,rva):
    # layout: directories, then name strings, then data entries, then data
    def sortkeys(d): 
        names=sorted([k for k in d if isinstance(k,str)]); ids=sorted([k for k in d if not isinstance(k,str)])
        return names+ids
    dirs=[]; # list of (level, dict)
    def count_dirs(d,level):
        n=16+8*len(d)
        if level<2:
            for k in d: n+=count_dirs(d[k],level+1)
        return n
    dirsize=count_dirs(tree,0)
    strings=b""; strmap={}
    def addstr(s):
        nonlocal strings
        if s in strmap: return strmap[s]
        off=len(strings); enc=s.encode("utf-16-le"); strings+=struct.pack("<H",len(s))+enc; strmap[s]=off; return off
    leaves=[]
    def collect(d,level):
        for k in sortkeys(d):
            if isinstance(k,str): addstr(k)
            if level<2: collect(d[k],level+1)
            else: leaves.append(d[k])
    collect(tree,0)
    if len(strings)%4: strings+=b"\0"*(4-len(strings)%4)
    strbase=dirsize; deBase=strbase+len(strings); dataBase=deBase+16*len(leaves)
    # data blobs
    blob=b""; dataoffs=[]
    for (d,cp) in leaves:
        if len(blob)%8: blob+=b"\0"*(8-len(blob)%8)
        dataoffs.append(len(blob)); blob+=d
    out=bytearray(dataBase+len(blob))
    # write dirs breadth by recursion with preallocated offsets
    pos=[0]; leafi=[0]
    def write_dir(d,level):
        me=pos[0]; keys=sortkeys(d)
        nn=sum(1 for k in keys if isinstance(k,str)); ni=len(keys)-nn
        struct.pack_into("<IIHHHH",out,me,0,0,0,0,nn,ni); pos[0]+=16+8*len(keys)
        for i,k in enumerate(keys):
            nameField=(0x80000000|(strbase+strmap[k])) if isinstance(k,str) else k
            if level<2:
                child=pos[0]; write_dir(d[k],level+1)
                struct.pack_into("<II",out,me+16+8*i,nameField,0x80000000|child)
            else:
                li=leafi[0]; leafi[0]+=1
                struct.pack_into("<II",out,me+16+8*i,nameField,deBase+16*li)
    write_dir(tree,0)
    out[strbase:strbase+len(strings)]=strings
    for li,(d,cp) in enumerate(leaves):
        struct.pack_into("<IIII",out,deBase+16*li,rva+dataBase+dataoffs[li],len(d),cp,0)
    out[dataBase:]=blob
    return bytes(out)
# find .rsrc section
rs=[s for s in pe.sections if s.VirtualAddress==pe.OPTIONAL_HEADER.DATA_DIRECTORY[2].VirtualAddress][0]
assert rs==pe.sections[-1], "rsrc not last section"
newrs=build_rsrc(newtree,rs.VirtualAddress)
fa=pe.OPTIONAL_HEADER.FileAlignment; sa=pe.OPTIONAL_HEADER.SectionAlignment
rawsize=(len(newrs)+fa-1)//fa*fa
rs.SizeOfRawData=rawsize; rs.Misc_VirtualSize=len(newrs)
pe.OPTIONAL_HEADER.DATA_DIRECTORY[2].Size=len(newrs)
pe.OPTIONAL_HEADER.DATA_DIRECTORY[4].VirtualAddress=0; pe.OPTIONAL_HEADER.DATA_DIRECTORY[4].Size=0   # drop signature
pe.OPTIONAL_HEADER.SizeOfImage=(rs.VirtualAddress+len(newrs)+sa-1)//sa*sa
hdr=bytearray(pe.write()[:rs.PointerToRawData])
outb=hdr+newrs+b"\0"*(rawsize-len(newrs))
p2=pefile.PE(data=bytes(outb)); p2.OPTIONAL_HEADER.CheckSum=p2.generate_checksum(); outb=p2.write()
open(dst,"wb").write(outb)
print("%s: %.1f MB -> %.2f MB (icons %d -> %d)"%(src.split('/')[-1],len(data)/1e6,len(outb)/1e6,len(icons),len(newicons)))
