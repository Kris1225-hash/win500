#!/bin/bash
# xtest.sh WORKER NAME : fresh base disk + w5 explorer as C:\Windows\explorer.exe (+ optional DEL list), boot, open it
cd /root/win500; id=$1; N=$2; O=/mnt/hdd/win500/ex/$N; rm -rf $O; mkdir -p $O
./freshdisk.sh $id || { echo "disk fail" > $O/result; exit; }
L=$(losetup -fP --show /dev/pve/vm-$id-disk-1); mp=/mnt/pt$id; mkdir -p $mp; ntfs-3g ${L}p2 $mp
cp w5shell/explorer.exe $mp/Windows/explorer.exe
[ -n "$DEL" ] && while read -r p; do [ -n "$p" ] && rm -f "$mp$p"; done < $DEL
umount $mp; losetup -d $L
qm start $id; sleep 20; timeout 400 ./waitqga.sh $id 380 >/dev/null || { echo "noqga" > $O/result; qm stop $id; exit; }
sleep 20; ./k.sh $id -k meta_l-e; sleep 10
echo "screendump $O/1.ppm" | qm monitor $id >/dev/null
echo done > $O/result
