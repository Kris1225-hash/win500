import json,os
F=json.load(open("/root/win500/fsindex2.json"))["files"]
fin={l.strip().lower():l.strip() for l in open("/root/win500/keep_final_v6.txt") if l.strip()}
def sz(k): return F[k][1] if k in F else 0
def S32(n): return "/windows/system32/"+n.lower()
groups=[]
# A: PB1-needed retest (old explorer gone), groups of 4
core={S32(x) for x in "rpcss.dll lsm.dll uDWM.dll fontdrvhost.exe crypt32.dll LogonController.dll Windows.UI.Logon.dll StateRepository.Core.dll WinTypes.dll usermgr.dll".split()}
pb1=[l.strip().lower() for l in open("/mnt/hdd/win500/gt/PB1/needed.txt") if l.strip()]
A=sorted([k for k in pb1 if k in fin and k not in core],key=sz,reverse=True)
# B: PB2 leftovers minus input/usb/net-core/pre-kernel
done=set()
for f in ("/mnt/hdd/win500/gt/PB2/removable.txt","/mnt/hdd/win500/gt/PB2/needed.txt"): done|={l.strip().lower() for l in open(f) if l.strip()}
ex={"/windows/system32/drivers/"+x for x in "kbdclass.sys mouclass.sys i8042prt.sys hidusb.sys mouhid.sys usbuhci.sys usbxhci.sys afd.sys nsiproxy.sys tcpipreg.sys".split()}|{"/windows/system32/drvmain.sdb"}
B=[]
for l in open("/root/win500/phaseB2.txt"):
    for x in l.strip().split("\t"):
        k=x.lower()
        if k and k in fin and k not in done and k not in ex and not k.endswith(".xml"): B.append(k)
B.sort(key=sz,reverse=True)
# C: never-tested extras
C=[]
for k in fin:
    n=k.split("/")[-1]
    if k.startswith("/windows/fonts/") and n in "seguisym.ttf seguivar.ttf segoeuil.ttf segoeuisl.ttf segoeuiz.ttf segoeuii.ttf seguisbi.ttf micross.ttf cour.ttf tahoma.ttf arial.ttf segoeicons.ttf segmdl2.ttf lucon.ttf".split(): C.append(k)
    elif "/microsoft.windowsterminal_" in k: C.append(k)
    elif k.startswith(("/windows/system32/wbem/","/windows/system32/windowspowershell/","/windows/media/")): C.append(k)
    elif k in {S32(x) for x in "PerfStringBackup.INI perfh009.dat perfc009.dat CoreUIComponents.dll hdwwiz.cpl FNTCACHE.DAT en-US/autochk.exe.mui en-US/WsmRes.dll.mui drivers/refs.sys drivers/ks.sys drivers/portcls.sys drivers/fastfat.sys drivers/cimfs.sys drivers/ClipSp.sys drivers/intelpep.sys drivers/spaceport.sys".split()}: C.append(k)
    elif k.startswith("/windows/systemresources/") and n in "wininet.dll.mun taskmgr.exe.mun crypt32.dll.mun propsys.dll.mun shsvcs.dll.mun windows.ui.taskmanager.pri".split(): C.append(k)
    elif "/caches/" in k and k.endswith(".db") or "wpndatabase" in k or "lockscreen___" in k or "structuredqueryschema" in k: C.append(k)
    elif "/common files/microsoft shared/ink/" in k: C.append(k)
# orphan muis
for k in fin:
    if k.endswith(".mui"):
        d=os.path.dirname(os.path.dirname(k)); b=os.path.basename(k)[:-4]
        if (d+"/"+b) not in fin and k not in C: C.append(k)
C=[k for k in dict.fromkeys(C) if k not in A and k not in B]
C.sort(key=sz,reverse=True)
out=[]
for lst,g in ((A,4),(B,6),(C,6)):
    for i in range(0,len(lst),g): out.append("\t".join(fin[k] for k in lst[i:i+g]))
open("/root/win500/phaseB8.txt","w").write("\n".join(out)+"\n")
for nm,lst in (("A pb1-retest",A),("B pb2-left",B),("C new",C)): print(nm,len(lst),"%.1f MB"%(sum(sz(k) for k in lst)/1e6))
print("lines",len(out))
