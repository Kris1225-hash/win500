#!/usr/bin/env python3
# cpin.py LIST MOUNTPOINT : copy files (bench paths) from /mnt/w5b into the mounted image
import sys,os,shutil
lst,mp=sys.argv[1],sys.argv[2]; n=0
for l in open(lst):
    p=l.strip()
    if not p: continue
    src="/mnt/w5b"+p; dst=mp+p
    if os.path.isfile(src):
        os.makedirs(os.path.dirname(dst),exist_ok=True); shutil.copyfile(src,dst); n+=1
print("cpin copied",n)
