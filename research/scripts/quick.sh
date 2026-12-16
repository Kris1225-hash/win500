#!/bin/bash
# quick.sh CFG TAG [DISK_MiB] : build + boot with clean BCD, wait for desktop, screenshot
cd /root/win500; CFG=$1; T=$2
qm stop 197 >/dev/null 2>&1
python3 build_keep.py $CFG | tail -1 && lvremove -fy pve/vm-197-disk-1 >/dev/null 2>&1
BCDV=clean INJECT=$INJECT NOMUN=$NOMUN ./build.sh 197 ${3:-2048} 36 $T 2>&1 | grep -E 'NTFS:|BUILT'
qm start 197; timeout 500 ./waitqga.sh 197 480; sleep 45; ./ss.sh 197 $T-desk >/dev/null 2>&1; echo shot shots/$T-desk.png
