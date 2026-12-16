import sys,re
# regfilter.py fin.reg MODE : keep only parts. modes (comma list): trees,clsid,iface,winrt,fonts,svc  ("none" = header only)
f,modes=sys.argv[1],set(sys.argv[2].split(","))
lines=open(f,encoding="utf-16",newline="").read().split("\r\n")
out=lines[:2]; i=2; cur=None; blk=[]
def kind(h):
    if "\\Services\\" in h and not h.startswith("[-"): return "svc"
    if "CurrentVersion\\Fonts]" in h: return "fonts"
    if "\\Classes\\CLSID\\" in h: return "clsid"
    if "\\Classes\\Interface\\" in h: return "iface"
    if "\\ActivatableClassId\\" in h: return "winrt"
    return "trees"
for l in lines[2:]:
    if l.startswith("["): cur=kind(l)
    if cur in modes: out.append(l)
open(f,"w",encoding="utf-16").write("\r\n".join(out)+"\r\n"); print("regfilter kept",len(out)-2,"lines for",modes)
