#!/bin/bash
# build.sh VMID DISK_MiB ESP_MiB tag   -- builds a slim disk for VMID from bench (VM 196, must be off)
# uses /root/win500/keep_files.txt + keep_dirs.txt
set -e
VMID=$1; DISK=$2; ESPM=$3; TAG=$4; W=/root/win500; S=/var/tmp/win500; mkdir -p $S
qm status 196 | grep -q stopped || { echo "bench running"; exit 1; }
lvremove -fy pve/win500src >/dev/null 2>&1 || true
lvcreate -q -s -n win500src pve/vm-196-disk-1 -kn >/dev/null 2>&1 || lvcreate -s -n win500src pve/vm-196-disk-1
lvchange -ay -K pve/win500src
SL=$(losetup -fP --show /dev/pve/win500src); mkdir -p /mnt/src; ntfs-3g -o noatime ${SL}p3 /mnt/src
python3 $W/prune.py /mnt/src $W/keep_files.txt $W/keep_dirs.txt | grep -v 'rmdir fail'
[ -z "$NOMUN" ] && python3 $W/munpass.py /mnt/src
[ -n "$SIGCATS" ] && python3 $W/sigstrip.py /mnt/src $SIGCATS
du -sx /mnt/src | awk '{printf "pruned volume du: %.1f MB\n",$1/1024}'
umount /mnt/src
H=/mnt/hdd/win500; mkdir -p $H; rm -f $H/$TAG.wim
wimlib-imagex capture ${SL}p3 $H/$TAG.wim "$TAG" --compress=none 2>&1 | tr "\r" "\n" | tail -1
# ESP files
mkdir -p /mnt/esp; mount -o ro ${SL}p1 /mnt/esp; rm -rf $S/esp-$TAG; cp -a /mnt/esp $S/esp-$TAG; umount /mnt/esp
losetup -d $SL; lvremove -fy pve/win500src >/dev/null
# trim ESP: only en-US + core
( cd $S/esp-$TAG/EFI/Microsoft/Boot && ls -d */ | grep -v -E '^(en-US|Fonts|Resources)/$' | xargs -r rm -rf; rm -f memtest.efi BCD.LOG* bootmgfw.efi bootmgr.efi kd*.dll SecureBootRecovery.efi; rm -rf ../Recovery; ( cd Fonts && ls | grep -v -E '^(wgl4_boot|segoe_slboot|segmono_boot)\.ttf$' | xargs -r rm -f ); rm -f en-US/memtest.efi.mui; cp /var/tmp/win500/bcd/BCD.${BCDV:-debug} BCD )
# target disk
DEV=/dev/pve/vm-$VMID-disk-1
if ! lvs pve/vm-$VMID-disk-1 >/dev/null 2>&1; then lvcreate -q -V ${DISK}M -T pve/data -n vm-$VMID-disk-1 >/dev/null; fi
lvchange -ay pve/vm-$VMID-disk-1
blkdiscard -f $DEV 2>/dev/null || true
sgdisk -Z $DEV >/dev/null 2>&1 || true
sgdisk -U 86DEC0FC-2750-4810-AC02-8619030044CE \
  -n 1:2048:+${ESPM}M -t 1:EF00 -u 1:0D2E568C-AADF-4C28-8C91-D00F446ABB1F -c 1:"EFI system partition" \
  -n 2:0:0 -t 2:0700 -u 2:9A2EB648-B1B9-492E-8AFD-42F90ED29B75 -c 2:"Basic data partition" $DEV >/dev/null
TL=$(losetup -fP --show $DEV); sleep 1
if [ $ESPM -lt 33 ]; then mkfs.fat -F 16 -s 1 -n SYSTEM ${TL}p1 >/dev/null; else mkfs.fat -F 32 -s 1 -n SYSTEM ${TL}p1 >/dev/null; fi
mount ${TL}p1 /mnt/esp; cp -r $S/esp-$TAG/. /mnt/esp/; du -sh /mnt/esp | awk '{print "ESP used:",$1}'; umount /mnt/esp
mkntfs -Q -L Windows -p $(sgdisk -i 2 $DEV | awk "/First sector/{print \$3}") -H 255 -S 63 ${TL}p2 >/dev/null
wimlib-imagex apply $H/$TAG.wim 1 ${TL}p2 2>&1 | tr "\r" "\n" | tail -1
mkdir -p /mnt/tgt
if [ -n "$INJECT" ]; then ntfs-3g ${TL}p2 /mnt/tgt && cp -r $INJECT/. /mnt/tgt/ && echo "injected $INJECT"; umount /mnt/tgt; fi
ntfs-3g -o ro ${TL}p2 /mnt/tgt; df -B1 /mnt/tgt | awk 'NR==2{printf "NTFS: used %.1f MB of %.1f MB\n",$3/1e6,$2/1e6}'; umount /mnt/tgt
losetup -d $TL
rm -f $H/$TAG.wim
echo BUILT $TAG
