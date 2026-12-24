# cdrw.ps1 - run oscdimg.exe on the staged disc tree. The bench has it attached as a second disk (label W5CDRW).
$ErrorActionPreference = "Continue"; $ProgressPreference = "SilentlyContinue"
Get-Disk | ? IsOffline | Set-Disk -IsOffline $false
Get-Disk | ? IsReadOnly | Set-Disk -IsReadOnly $false
Start-Sleep 3
$v = Get-Volume | ? FileSystemLabel -eq 'W5CDRW' | Select -First 1
if (-not $v) { "CDRW FAIL: staging disk not found"; exit 1 }
if (-not $v.DriveLetter) { Get-Partition -Volume $v | Add-PartitionAccessPath -AccessPath 'W:\'; $d = 'W:' } else { $d = "$($v.DriveLetter):" }
# two El Torito entries: platform 0 (BIOS, etfsboot.com) and platform EF (UEFI, efisys). -m: the builder checks the size itself
$boot = "-bootdata:2#p0,e,b$d\etfsboot.com#pEF,e,b$d\efisys.bin"
& "$d\oscdimg.exe" -m -o -u2 -udfver102 -lWIN500 $boot "$d\root" "$d\win500-cdrw.iso" 2>&1 | % { "$_" }
if ($LASTEXITCODE -ne 0) { "CDRW FAIL: oscdimg exit code $LASTEXITCODE"; exit 1 }
Write-VolumeCache -DriveLetter $d[0]
"CDRW OK"
