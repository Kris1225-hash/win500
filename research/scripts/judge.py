import sys,os,glob
from PIL import Image,ImageChops,ImageStat
sys.path.insert(0,'/mnt/hdd/win500/hv'); from pxdiff import pxchanged
O=sys.argv[1]; R="/mnt/hdd/win500/pt/REF"; bad=[]
ev=open(O+"/events.txt").read().splitlines() if os.path.exists(O+"/events.txt") else []
refev=set(open(R+"/events.txt").read().splitlines()) if os.path.exists(R+"/events.txt") else set()
pop=[e for e in ev if "Application Popup" in e and e not in refev]
newev=[e for e in ev if e not in refev and "Application Popup" not in e]
if pop: bad.append("popup:"+pop[0][:120])
diffs=[]
for f in sorted(glob.glob(O+"/*.png")):
    b=os.path.basename(f); r=os.path.join(R,b)
    if not os.path.exists(r): continue
    a=Image.open(f).convert("L").resize((256,160)); c=Image.open(r).convert("L").resize((256,160))
    d=ImageStat.Stat(ImageChops.difference(a,c)).mean[0]; diffs.append((b,round(d,1)))
    if d>(5 if "taskmgr" in b else 3): bad.append("diff %s %.1f"%(b,d))
    if "taskmgr" not in b:
        px=pxchanged(f,r)
        if px>150: bad.append("px %s %d"%(b,px))
try:
    from ghost import ghost
    if os.path.exists(O+"/6notepad.png") and ghost(O+"/6notepad.png")>50 and ghost(R+"/6notepad.png")<=50: bad.append("ghosting")
except Exception: pass
refshots=set(os.path.basename(x) for x in glob.glob(R+"/*.png")); myshots=set(os.path.basename(x) for x in glob.glob(O+"/*.png"))
if refshots-myshots: bad.append("missing shots %d"%len(refshots-myshots))
if os.path.exists(O+"/verdict") and open(O+"/verdict").read().startswith("FAIL noqga"): bad.append("noqga")
print(("FAIL " if bad else "PASS ")+"; ".join(bad)+" | "+" ".join("%s=%s"%x for x in diffs)+(" | newev:%d"%len(newev)))
