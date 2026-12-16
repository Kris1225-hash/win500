#!/bin/bash
# final.sh TAG [VMID=197] : full pipeline -> VM $V on a 476MiB disk (raw)
set -e -o pipefail; T=$1; V=${2:-197}; cd /root/win500
L=$(losetup -fP -r --show /dev/pve/vm-196-disk-1); echo $L > loopdev; ntfs-3g -o ro,noatime ${L}p3 /mnt/w5
python3 mkfinal.py $T
umount /mnt/w5; losetup -d $L
qm stop $V >/dev/null 2>&1 || true; sleep 2
for l in $(losetup -a | grep "$(readlink -f /dev/pve/vm-$V-disk-1 2>/dev/null || echo none)" | cut -d: -f1); do losetup -d $l; done
lvremove -fy pve/vm-$V-disk-1 >/dev/null 2>&1 || true
BCDV=clean INJECT=/mnt/hdd/win500/inject-final ./build.sh $V 2048 8 $T 2>&1 | grep -E 'mun pass|injected|NTFS|BUILT'
./finalize.sh $V keep_final_$T.txt keep_build_$T.txt 2>&1 | grep -E 'regfilter|deleted|set values|removed build|NTFS used|winprune|curslim|ABORT|retrying|failed|mkwinners|mkregdel|mkdrvdel|regdel:'
# verification boot (hive compaction happens here) + clean shutdown
qm start $V; timeout 500 ./waitqga.sh $V 480; ok=0
for i in $(seq 1 24); do sleep 10; u=$(qm guest cmd $V get-users 2>/dev/null | tr -d ' \n'); [ -n "$u" ] && [ "$u" != "[]" ] && { ok=1; break; }; done
[ $ok = 1 ] || { echo "VERIFY FAIL: no user logged on after verification boot"; qm stop $V; exit 1; }
echo "verify: user logged on"; sleep 30
qm guest cmd $V shutdown >/dev/null 2>&1; for i in $(seq 1 100); do qm status $V | grep -q stopped && break; sleep 3; done
lvremove -fy pve/win500-final-2g >/dev/null 2>&1 || true
lvrename pve/vm-$V-disk-1 pve/win500-final-2g >/dev/null
# final cleanup on the 2G image: drop the test agent and runtime junk
L2=$(losetup -fP --show /dev/pve/win500-final-2g); ntfs-3g ${L2}p2 /mnt/tgt
rm -rf "/mnt/tgt/Program Files/Qemu-ga" "/mnt/tgt/Program Files/Spice Agent"
T2=/mnt/tgt/Windows/System32; find $T2/LogFiles $T2/WDI/LogFiles $T2/SleepStudy $T2/drivers/DriverData/LogFiles -type f -name '*.etl*' -delete 2>/dev/null || true
rm -rf /mnt/tgt/Windows/Prefetch/ReadyBoot 2>/dev/null || true
find /mnt/tgt/Windows/System32/config /mnt/tgt/Windows/ServiceProfiles /mnt/tgt/Users -type f \( -name '*.TM.blf' -o -name '*.regtrans-ms' \) -delete 2>/dev/null || true
rm -f /mnt/tgt/ProgramData/Microsoft/Windows/AppRepository/StateRepository-*.srd* /mnt/tgt/Users/user/AppData/Local/Microsoft/Windows/Caches/*.db 2>/dev/null || true
rm -f /mnt/tgt/Windows/System32/winevt/Logs/*.evtx; rm -rf /mnt/tgt/Windows/Temp/* /mnt/tgt/Users/user/AppData/Local/Temp/* /mnt/tgt/Windows/Prefetch/* 2>/dev/null || true
umount /mnt/tgt; losetup -d $L2
./repack.sh win500-final-2g $V 476 4
echo FINAL $T DONE
