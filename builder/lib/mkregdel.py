#!/usr/bin/env python3
# mkregdel.py fin_all.reg winners.reg out.lst : key list for regdel.exe (CLSID/Interface/WinRT dead entries + dead Winners)
import sys
out=[]
def keys(f,filt):
    try: s=open(f,encoding="utf-16").read()
    except FileNotFoundError: return
    for l in s.splitlines():
        l=l.strip()
        if l.startswith("[-") and l.endswith("]") and filt(l): out.append(l[2:-1])
keys(sys.argv[1],lambda l: "\\Classes\\CLSID\\" in l or "\\Classes\\Interface\\" in l or "\\ActivatableClassId\\" in l)
keys(sys.argv[2],lambda l: True)
open(sys.argv[3],"w").write("\n".join(out)+"\n"); print("mkregdel: %d keys"%len(out))
