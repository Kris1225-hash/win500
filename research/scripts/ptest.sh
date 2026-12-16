#!/bin/bash
# ptest.sh WORKER NAME listfile  -- test deleting files (listfile, one path per line) from base image
# base = LV pve/win500-base (thin snapshot of finalized image). Verdict in /mnt/hdd/win500/pt/NAME/verdict
W=/root/win500; id=$1; N=$2; LIST=$3; O=/mnt/hdd/win500/pt/$N; mkdir -p $O; cd $W
cp $LIST $O/list.txt
./freshdisk.sh $id || { echo "FAIL disk" > $O/verdict; exit; }
mp=/mnt/pt$id; mkdir -p $mp
L=$(losetup -fP --show /dev/pve/vm-$id-disk-1); ntfs-3g ${L}p2 $mp
python3 - $mp $LIST <<'EOP' > $O/deleted.txt
import os,sys
mp=sys.argv[1]; n=0
for l in open(sys.argv[2]):
    p=l.strip().strip("/")
    if not p: continue
    cur=mp; ok=True
    for part in p.split("/"):
        try: m=[x for x in os.listdir(cur) if x.lower()==part.lower()]
        except Exception: ok=False; break
        if not m: ok=False; break
        cur=os.path.join(cur,m[0])
    if ok and os.path.isfile(cur): os.unlink(cur); print(cur[len(mp):]); n+=1
print("deleted",n,file=sys.stderr)
EOP
[ -n "$PRECMD" ] && eval "$PRECMD $mp" > $O/precmd.txt 2>&1
umount $mp; losetup -d $L
qm start $id >/dev/null 2>&1
if ! timeout 420 ./waitqga.sh $id 400 >/dev/null; then echo "FAIL noqga" > $O/verdict; ./ss.sh $id ../../../mnt/hdd/win500/pt/$N/noqga >/dev/null 2>&1; qm stop $id; exit; fi
sleep 25; qm sendkey $id esc
qm guest cmd $id network-get-interfaces > $O/net.json 2>&1
qm guest exec $id --timeout 30 -- cmd /c "echo @echo w5batchok> C:\w5b.cmd & C:\w5b.cmd & reg query HKLM\SYSTEM\Setup /v OOBEInProgress" > $O/bat.json 2>&1
K=./k.sh; S() { ./ss.sh $id ../../../mnt/hdd/win500/pt/$N/$1 >/dev/null 2>&1; }
S 0desk
$K $id -k meta_l; sleep 5; S 1start; $K $id -k esc; sleep 2
$K $id -k meta_l-e; sleep 6; S 2explorer; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "cmd"; $K $id -k ret; sleep 4; $K $id "ver"; $K $id -k ret; sleep 2; S 3cmd; $K $id "exit"; $K $id -k ret; sleep 2
$K $id -k ctrl-shift-esc; sleep 6; S 4taskmgr; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "control"; $K $id -k ret; sleep 12; S 5control; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "notepad"; $K $id -k ret; sleep 6; S 6notepad; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-d; sleep 1; $K $id -k shift-f10; sleep 3; S 7ctx; $K $id -k esc; sleep 1
$K $id -k meta_l-r; sleep 2; $K $id "regedit"; $K $id -k ret; sleep 5; S 8uac; $K $id -k left; sleep 1; $K $id -k ret; sleep 5; S 9regedit; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-l; sleep 6; S a_lock; $K $id -k spc; sleep 4; $K $id "CHANGEME"; $K $id -k ret; sleep 10; S b_unlocked
qm guest cmd $id shutdown >/dev/null 2>&1; for i in $(seq 1 60); do qm status $id | grep -q stopped && break; sleep 3; done; qm stop $id >/dev/null 2>&1
L=$(losetup -fP -r --show /dev/pve/vm-$id-disk-1); ntfs-3g -o ro ${L}p2 $mp
python3 $W/evpop.py $mp/Windows/System32/winevt/Logs/System.evtx > $O/events.txt 2>/dev/null
umount $mp; losetup -d $L
python3 $W/judge.py $O > $O/verdict
for t in w5batchok OOBEInProgress; do if grep -q $t /mnt/hdd/win500/pt/REF/bat.json 2>/dev/null && ! grep -q $t $O/bat.json; then v=$(cat $O/verdict); echo "FAIL nobatch-$t; $v" > $O/verdict; fi; done
if grep -q '"ip-address" : "192\.168\.' /mnt/hdd/win500/pt/REF/net.json 2>/dev/null && ! grep -q '"ip-address" : "192\.168\.' $O/net.json; then v=$(cat $O/verdict); echo "FAIL nonet; $v" > $O/verdict; fi
cat $O/verdict
