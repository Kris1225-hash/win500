#!/bin/bash
# iter.sh TAG [secs] : rebuild from cfg-v1.json, boot under kd, collect frames + kd hits
T=$1; W=${2:-90}; cd /root/win500
qm stop 197 >/dev/null 2>&1; ./kd.sh stop >/dev/null 2>&1
python3 build_keep.py ${CFG:-cfg-v1.json} && lvremove -fy pve/vm-197-disk-1 >/dev/null 2>&1
./build.sh 197 ${DISK:-2048} 36 v1 2>&1 | grep -E 'NTFS:|BUILT'
qm start 197 && KDCMDS="${KDCMDS:-b;.reload;kv 40;.echo ==DONE==}" ./kd.sh start >/dev/null
n=$((W/10)); for i in $(seq 1 $n); do sleep 10; ./ss.sh 197 $T-$i >/dev/null 2>&1; done
./kd.sh log 3000 > kdlog-$T.txt
grep -E 'Terminating|Fatal System Error|\(0x|DriverEntry failed|BGFX|Break instruction' kdlog-$T.txt | head -8
cd shots; ls $T-*.png >/dev/null 2>&1 && python3 ../sheet.py $T.png $(ls $T-*.png | sort -t- -k2 -n | tail -6)
