#!/bin/bash
# mkbase.sh : new win500-base = snapshot of win500-final-2g + qemu-ga/spice files from bench (old base -> win500-base-prev)
set -e; cd /root/win500
lvremove -fy pve/win500-base-prev >/dev/null 2>&1 || lvrename pve/win500-base-prev pve/win500-base-old$(date +%H%M) >/dev/null 2>&1 || true
lvrename pve/win500-base pve/win500-base-prev >/dev/null
lvcreate -q -s -n win500-base pve/win500-final-2g >/dev/null 2>&1; lvchange -q -ay -K pve/win500-base
L=$(losetup -fP --show /dev/pve/win500-base); mkdir -p /mnt/rb; ntfs-3g ${L}p2 /mnt/rb
cp -r "/mnt/w5b/Program Files/Qemu-ga" "/mnt/rb/Program Files/"
[ -d "/mnt/w5b/Program Files/Spice Agent" ] && cp -r "/mnt/w5b/Program Files/Spice Agent" "/mnt/rb/Program Files/" || true
df -B1 /mnt/rb | awk 'NR==2{printf "base NTFS used: %.1f MB\n",$3/1e6}'
umount /mnt/rb; losetup -d $L
echo BASE OK
