#!/bin/bash
# final build -> 199 (pristine), copy raw to 195, CompactOS copy into 199
set -e; cd /root/win500
./final.sh v7 199
lvremove -fy pve/vm-195-disk-1 >/dev/null 2>&1 || true
lvcreate -q -V 476M -T pve/data -n vm-195-disk-1 >/dev/null 2>&1
dd if=/dev/pve/vm-199-disk-1 of=/dev/pve/vm-195-disk-1 bs=4M conv=sparse status=none
cmp /dev/pve/vm-199-disk-1 /dev/pve/vm-195-disk-1 && echo "raw copied to 195"
./compactos2.sh vm-195-disk-1 199
echo ALL DONE
