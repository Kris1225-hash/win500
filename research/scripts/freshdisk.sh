#!/bin/bash
# freshdisk.sh VMID [ORIGIN] : stop VM, recreate vm-ID-disk-1 as thin snapshot of ORIGIN (default win500-base)
id=$1; O=${2:-win500-base}
qm stop $id >/dev/null 2>&1; for i in $(seq 1 20); do qm status $id | grep -q stopped && break; sleep 1; done
for l in $(losetup -a | grep "$(readlink -f /dev/pve/vm-$id-disk-1 2>/dev/null || echo none)" | cut -d: -f1); do losetup -d $l; done
for i in $(seq 1 30); do lvremove -fy pve/vm-$id-disk-1 >/dev/null 2>&1; lvs pve/vm-$id-disk-1 >/dev/null 2>&1 || break; sleep 2; done
lvs pve/vm-$id-disk-1 >/dev/null 2>&1 && { echo "freshdisk: cannot remove"; exit 1; }
lvcreate -q -s -n vm-$id-disk-1 pve/$O >/dev/null 2>&1 && lvchange -q -ay -K pve/vm-$id-disk-1 && exit 0
echo "freshdisk: create failed"; exit 1
