#!/bin/bash
# gaitest.sh WORKER NAME LIST : cpin LIST into fresh base clone + gai.exe, boot, run gai via qga
cd /root/win500; id=$1; N=$2; LIST=$3; O=/mnt/hdd/win500/pt/$N; mkdir -p $O
./freshdisk.sh $id ${ORIGIN:-win500-base} || exit 1
mp=/mnt/pt$id; mkdir -p $mp; L=$(losetup -fP --show /dev/pve/vm-$id-disk-1); ntfs-3g ${L}p2 $mp
[ -s "$LIST" ] && python3 cpin.py $LIST $mp > $O/cpin.txt
cp w5shell/tools/gai.exe $mp/Windows/gai.exe; umount $mp; losetup -d $L
qm start $id >/dev/null 2>&1
if timeout 420 ./waitqga.sh $id 400 >/dev/null; then sleep 20; ./c $id 'C:\Windows\gai.exe localhost' > $O/gai.txt 2>&1; else echo noqga > $O/gai.txt; fi
qm stop $id >/dev/null 2>&1
