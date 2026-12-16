import sys,re,collections
img=set(); fio=collections.Counter(); reg=collections.Counter()
pat=re.compile(r'"([^"]*)"\s*$')
def norm(p):
    p=p.replace("\\","/")
    for pre in ("/SystemRoot/","/Device/HarddiskVolume3/","/??/C:/","C:/","/??/c:/"):
        if p.lower().startswith(pre.lower()):
            return ("/Windows/" if pre=="/SystemRoot/" else "/")+p[len(pre):]
    return None
with open(sys.argv[1],errors="replace") as f:
    for l in f:
        h=" "+l[:40].lstrip()
        if h.startswith(" Image,"):
            m=pat.search(l)
            if m:
                p=norm(m.group(1))
                if p: img.add(p.lower())
        elif re.match(r" FileIo, +(Create|FileCreate|FileRundown)",h):
            m=pat.search(l)
            if m:
                p=norm(m.group(1))
                if p: fio[p.lower()]+=1
        elif re.match(r" Registry, +KCB(Create|Rundown)",h):
            m=pat.search(l)
            if m: reg[m.group(1).upper()]+=1
open("img.txt","w").write("\n".join(sorted(img)))
open("fio.txt","w").write("\n".join(sorted(fio)))
open("regkcb.txt","w").write("\n".join(sorted(reg)))
print(len(img),"images",len(fio),"files",len(reg),"kcbs")
