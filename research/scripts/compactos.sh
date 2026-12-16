#!/bin/bash
# compactos.sh : LZX-compress a copy of VM 197's final disk via VM 198, result becomes VM 199's disk
set -e; cd /root/win500
qm stop 197 >/dev/null 2>&1 || true; qm stop 199 >/dev/null 2>&1 || true
lvremove -fy pve/vm-199-disk-1 >/dev/null 2>&1 || true
SZ=$(blockdev --getsize64 /dev/pve/vm-197-disk-1)
lvcreate -q -V $((SZ/1048576))M -T pve/data -n vm-199-disk-1 >/dev/null
dd if=/dev/pve/vm-197-disk-1 of=/dev/pve/vm-199-disk-1 bs=4M conv=sparse status=none
qm set 198 --sata2 local-lvm:vm-199-disk-1 >/dev/null
qm start 198; timeout 400 ./waitqga.sh 198 380
cat > /tmp/w500/cos.ps1 <<'EOP'
$p = Get-Partition | ? { $_.Type -eq 'Basic' -and $_.Size -lt 1GB } | ? { (Get-Volume -Partition $_).FileSystemLabel -eq 'Windows' } | Select -First 1
if (-not $p.DriveLetter) { $p | Add-PartitionAccessPath -AccessPath 'W:\'; $d='W' } else { $d=$p.DriveLetter }
"compacting ${d}:"
cmd /c "compact /c /s:${d}:\ /a /i /exe:lzx * > C:\dbg\cos.log 2>&1"
(Get-Volume -DriveLetter $d | % { "{0:N1} MB used" -f (($_.Size-$_.SizeRemaining)/1MB) })
EOP
./g 198 "$(cat /tmp/w500/cos.ps1)"
qm shutdown 198 --timeout 300; qm set 198 --delete sata2 >/dev/null
echo COMPACT DONE
