#!/bin/bash
# compactos2.sh SRC_LV DST_VMID : LZX-compress (WOF, CompactOS rules) a copy of SRC_LV via VM 198 -> vm-DST-disk-1
set -e -o pipefail; cd /root/win500; SRC=$1; D=$2
qm stop $D >/dev/null 2>&1 || true; qm stop 198 >/dev/null 2>&1 || true
lvremove -fy pve/vm-$D-disk-1 >/dev/null 2>&1 || true
SZ=$(blockdev --getsize64 /dev/pve/$SRC)
lvcreate -q -V $((SZ/1048576))M -T pve/data -n vm-$D-disk-1 >/dev/null
dd if=/dev/pve/$SRC of=/dev/pve/vm-$D-disk-1 bs=4M conv=sparse status=none
qm set 198 --sata2 local-lvm:vm-$D-disk-1 >/dev/null
qm start 198; timeout 400 ./waitqga.sh 198 380
cat > /mnt/hdd/win500/hv/cos.ps1 <<'EOP'
$p = Get-Partition | ? { $_.Type -eq 'Basic' -and $_.Size -lt 1GB } | ? { (Get-Volume -Partition $_).FileSystemLabel -eq 'Windows' } | Select -First 1
if (-not $p.DriveLetter) { $p | Add-PartitionAccessPath -AccessPath 'W:\'; $d='W' } else { $d=$p.DriveLetter }
$v=Get-Volume -DriveLetter $d; "before: {0:N1} MB used" -f (($v.Size-$v.SizeRemaining)/1MB)
cmd /c "compact /c /s:${d}:\ /a /i /exe:lzx * > C:\dbg\cos.log 2>&1"
# CompactOS exclusions (WimBootCompress.ini PrepopulateList + CompressionExclusionList) + all hives
$ex = @("Windows\System32\ntoskrnl.exe","Windows\System32\winload.efi","Windows\System32\winload.exe","Windows\System32\winresume.efi","Windows\System32\winresume.exe","Windows\System32\drivers\wof.sys")
foreach ($f in $ex) { if (Test-Path "${d}:\$f") { cmd /c "compact /u /a /exe `"${d}:\$f`" >> C:\dbg\cos.log 2>&1" } }
cmd /c "compact /u /s:${d}:\Windows\System32\config /a /i /exe * >> C:\dbg\cos.log 2>&1"
if (Test-Path "${d}:\Windows\System32\PlatformManifest") { cmd /c "compact /u /s:${d}:\Windows\System32\PlatformManifest /a /i /exe * >> C:\dbg\cos.log 2>&1" }
$v=Get-Volume -DriveLetter $d; "after: {0:N1} MB used, {1:N1} MB free" -f (($v.Size-$v.SizeRemaining)/1MB), ($v.SizeRemaining/1MB)
Get-Content C:\dbg\cos.log -Tail 3
EOP
./g 198 "$(cat /mnt/hdd/win500/hv/cos.ps1)"
qm shutdown 198 --timeout 300; qm set 198 --delete sata2 >/dev/null
echo COMPACT DONE
