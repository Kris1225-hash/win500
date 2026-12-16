#!/usr/bin/env python3
# munpass.py MOUNTROOT : shrink every .mun > 200KB under Windows/SystemResources in place (icons <= 48px, PNG)
import os,sys,subprocess,glob,tempfile
root=sys.argv[1]; tot0=tot1=0; here=os.path.dirname(os.path.abspath(__file__))
fd,tmp=tempfile.mkstemp(suffix=".mun"); os.close(fd); os.unlink(tmp)
for p in glob.glob(root+"/Windows/SystemResources/**/*.mun",recursive=True):
    if os.path.islink(p) or os.path.getsize(p)<200000: continue
    r=subprocess.run([sys.executable,os.path.join(here,"munslim.py"),p,tmp],capture_output=True,text=True)
    if r.returncode or not os.path.exists(tmp): print("skip",p,r.stderr[-200:]); continue
    a=os.path.getsize(p); b=os.path.getsize(tmp)
    if b<a:
        with open(p,"r+b") as f: f.write(open(tmp,"rb").read()); f.truncate()
        tot0+=a; tot1+=b
    os.unlink(tmp)
print("mun pass: %.1f MB -> %.1f MB"%(tot0/1e6,tot1/1e6))
