#!/bin/bash
# repack.sh SRC_LV DST_VMID DISK_MiB ESP_MiB : copy a finalized system onto a fresh (small) disk
set -e -o pipefail; SRC=$1; id=$2; DISK=$3; ESPM=$4; H=/mnt/hdd/win500
lvchange -ay -K pve/$SRC 2>/dev/null || true
SL=$(losetup -fP -r --show /dev/pve/$SRC)
rm -f $H/repack.wim; wimlib-imagex capture ${SL}p2 $H/repack.wim repack --compress=none 2>&1 | tr "\r" "\n" | tail -1
mkdir -p /mnt/esp; mount -o ro ${SL}p1 /mnt/esp; rm -rf /var/tmp/win500/esp-repack; cp -a /mnt/esp /var/tmp/win500/esp-repack; umount /mnt/esp
losetup -d $SL
DEV=/dev/pve/vm-$id-disk-1
qm stop $id >/dev/null 2>&1 || true
for l in $(losetup -a | grep "$(readlink -f $DEV 2>/dev/null || echo none)" | cut -d: -f1); do losetup -d $l; done
lvremove -fy pve/vm-$id-disk-1 >/dev/null 2>&1 || true
lvcreate -q -V ${DISK}M -T pve/data -n vm-$id-disk-1 >/dev/null
sgdisk -Z $DEV >/dev/null 2>&1 || true
sgdisk -U 86DEC0FC-2750-4810-AC02-8619030044CE \
  -n 1:2048:+${ESPM}M -t 1:EF00 -u 1:0D2E568C-AADF-4C28-8C91-D00F446ABB1F -c 1:"EFI system partition" \
  -n 2:0:0 -t 2:0700 -u 2:9A2EB648-B1B9-492E-8AFD-42F90ED29B75 -c 2:"Basic data partition" $DEV >/dev/null
TL=$(losetup -fP --show $DEV); sleep 1
if [ $ESPM -lt 33 ]; then mkfs.fat -F 16 -s 1 -n SYSTEM ${TL}p1 >/dev/null; else mkfs.fat -F 32 -s 1 -n SYSTEM ${TL}p1 >/dev/null; fi
mount ${TL}p1 /mnt/esp; cp -r /var/tmp/win500/esp-repack/. /mnt/esp/; umount /mnt/esp
mkntfs -Q -L Windows -p $(sgdisk -i 2 $DEV | awk '/First sector/{print $3}') -H 255 -S 63 ${TL}p2 >/dev/null
wimlib-imagex apply $H/repack.wim 1 ${TL}p2 2>&1 | tr "\r" "\n" | tail -1
mkdir -p /mnt/tgt; ntfs-3g -o ro ${TL}p2 /mnt/tgt; df -B1 /mnt/tgt | awk 'NR==2{printf "repacked NTFS: used %.1f MB of %.1f MB\n",$3/1e6,$2/1e6}'; umount /mnt/tgt
losetup -d $TL; rm -f $H/repack.wim
echo "disk bytes: $(blockdev --getsize64 $DEV)"
