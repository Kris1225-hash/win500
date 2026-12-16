#!/bin/bash
# finexp.sh NAME FILTER : restore v4nf snapshot -> finalize with filter -> boot -> screenshot
cd /root/win500; qm stop 197 >/dev/null 2>&1
for l in $(losetup -a | grep "$(readlink -f /dev/pve/vm-197-disk-1)" | cut -d: -f1); do losetup -d $l; done
for i in $(seq 1 30); do lvremove -fy pve/vm-197-disk-1 >/dev/null 2>&1 && break; sleep 2; done
lvs pve/vm-197-disk-1 >/dev/null 2>&1 && { echo "RESTORE FAILED"; exit 1; }
lvcreate -q -s -n vm-197-disk-1 pve/win500-v4nf >/dev/null 2>&1; lvchange -q -ay -K pve/vm-197-disk-1
lvs --noheadings -o origin pve/vm-197-disk-1 | grep -q win500-v4nf || { echo "NOT FRESH"; exit 1; }
FINFILTER="$2" ./finalize.sh 197 keep_final_v4.txt keep_build_v4.txt 2>&1 | grep -E 'regfilter|deleted|set values'
qm start 197; timeout 500 ./waitqga.sh 197 480; sleep 40; ./ss.sh 197 fx-$1 >/dev/null 2>&1; echo shot fx-$1
