#!/bin/bash
# rebase.sh listfile : new win500-base = current base minus files in list (old base kept as win500-base-prev)
set -e; cd /root/win500
lvremove -fy pve/win500-base-prev >/dev/null 2>&1 || true
lvrename pve/win500-base pve/win500-base-prev >/dev/null
lvcreate -q -s -n win500-base pve/win500-base-prev >/dev/null 2>&1; lvchange -q -ay -K pve/win500-base
L=$(losetup -fP --show /dev/pve/win500-base); mkdir -p /mnt/rb; ntfs-3g ${L}p2 /mnt/rb
python3 - /mnt/rb $1 <<'EOP'
import os,sys
mp=sys.argv[1]; n=0
for l in open(sys.argv[2]):
    p=l.strip().strip("/")
    if not p: continue
    cur=mp; ok=True
    for part in p.split("/"):
        try: m=[x for x in os.listdir(cur) if x.lower()==part.lower()]
        except Exception: ok=False; break
        if not m: ok=False; break
        cur=os.path.join(cur,m[0])
    if ok and os.path.isfile(cur): os.unlink(cur); n+=1
print("rebase removed",n)
EOP
df -B1 /mnt/rb | awk 'NR==2{printf "base NTFS used: %.1f MB\n",$3/1e6}'
umount /mnt/rb; losetup -d $L
