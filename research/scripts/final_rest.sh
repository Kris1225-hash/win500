#!/bin/bash
set -e; T=$1; V=${2:-197}; cd /root/win500
./finalize.sh $V keep_final_$T.txt keep_build_$T.txt 2>&1 
# verification boot (hive compaction happens here) + clean shutdown
qm start $V; timeout 500 ./waitqga.sh $V 480; sleep 45
qm guest cmd $V shutdown >/dev/null 2>&1; for i in $(seq 1 100); do qm status $V | grep -q stopped && break; sleep 3; done
lvremove -fy pve/win500-final-2g >/dev/null 2>&1 || true
lvrename pve/vm-$V-disk-1 pve/win500-final-2g >/dev/null
# final cleanup on the 2G image: drop the test agent and runtime junk
L2=$(losetup -fP --show /dev/pve/win500-final-2g); ntfs-3g ${L2}p2 /mnt/tgt
rm -rf "/mnt/tgt/Program Files/Qemu-ga" "/mnt/tgt/Program Files/Spice Agent"
rm -f /mnt/tgt/Windows/System32/winevt/Logs/*.evtx; rm -rf /mnt/tgt/Windows/Temp/* /mnt/tgt/Users/user/AppData/Local/Temp/* /mnt/tgt/Windows/Prefetch/* 2>/dev/null || true
umount /mnt/tgt; losetup -d $L2
./repack.sh win500-final-2g $V 476 8
echo FINAL $T DONE
