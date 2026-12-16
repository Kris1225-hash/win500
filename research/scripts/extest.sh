#!/bin/bash
# cptest.sh WORKER NAME restore_list : restore files from bench into fresh base clone, test Control Panel
CMD=${CMD:-explorer}
cd /root/win500; id=$1; N=$2; R=$3; O=/mnt/hdd/win500/ex/$N; mkdir -p $O
./freshdisk.sh $id || { echo "disk fail" > $O/result; exit; }
L=$(losetup -fP --show /dev/pve/vm-$id-disk-1); mp=/mnt/pt$id; mkdir -p $mp; ntfs-3g ${L}p2 $mp
n=0; while read -r p; do [ -z "$p" ] && continue; src="/mnt/w5$p"; [ -f "$src" ] || continue; mkdir -p "$mp$(dirname "$p")"; cp "$src" "$mp$p" && n=$((n+1)); done < $R
echo "restored $n" > $O/log; umount $mp; losetup -d $L
qm start $id; sleep 20; timeout 400 ./waitqga.sh $id 380 >/dev/null || { echo "noqga" > $O/result; qm stop $id; exit; }
sleep 20; ./k.sh $id -k meta_l-r; sleep 3; ./k.sh $id " $CMD"; ./k.sh $id -k ret; sleep ${WAIT:-25}
echo "screendump $O/cp.ppm" | qm monitor $id >/dev/null
python3 -c "
from PIL import Image; im=Image.open('$O/cp.ppm').convert('RGB'); w,h=im.size
px=[im.getpixel((x,y)) for x in range(w//4,3*w//4,8) for y in range(h//4,3*h//4,8)]
white=sum(1 for p in px if min(p)>235)/len(px); print('OPEN' if white>0.3 else 'MISSING', round(white,2))" > $O/result
qm stop $id; cat $O/result
