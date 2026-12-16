#!/usr/bin/env python3
# hvapply.py MODE MOUNTPOINT : PRECMD for ptest: apply genreg deletions of MODE (clsid,iface,winrt,winners) to the mounted image's hives
import sys,os,subprocess,shutil,tempfile
mode,mp=sys.argv[1],sys.argv[2]; W="/root/win500"; C=os.path.join(mp,"Windows/System32/config")
t=tempfile.mkdtemp(dir="/mnt/hdd/win500/hv")
for h in ("SOFTWARE","SYSTEM"): shutil.copy(os.path.join(C,h),t)
keep=os.environ.get("HVKEEP","/mnt/hdd/win500/hv/fin_est.txt")
print(subprocess.run(["python3",W+"/genreg.py",t+"/SOFTWARE",t+"/SYSTEM",keep,t+"/x.reg"],capture_output=True,text=True).stdout)
m=[x for x in mode.split(",") if x!="winners"]
if m:
    print(subprocess.run(["python3",W+"/regfilter.py",t+"/x.reg",",".join(m)],capture_output=True,text=True).stdout)
    print(subprocess.run(["python3",W+"/hiveprune.py",C+"/SOFTWARE","HKEY_LOCAL_MACHINE\\SOFTWARE",t+"/x.reg"],capture_output=True,text=True).stdout)
if "winners" in mode.split(","):
    print(subprocess.run(["python3",W+"/winprune.py",mp],capture_output=True,text=True).stdout)
for f in os.listdir(C):
    if f.upper().startswith("SOFTWARE.LOG"): os.unlink(os.path.join(C,f))
shutil.rmtree(t)
