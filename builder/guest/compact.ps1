# compact.ps1 - CompactOS (WOF LZX) a slim win500 disk that is attached to the bench VM as a second disk.
# Same rules as Windows' own CompactOS (WimBootCompress.ini): boot-critical files and hives stay uncompressed.
$ErrorActionPreference = "Continue"; $ProgressPreference = "SilentlyContinue"
Get-Disk | ? IsOffline | Set-Disk -IsOffline $false
Get-Disk | ? IsReadOnly | Set-Disk -IsReadOnly $false
Start-Sleep 3
$p = Get-Partition | ? { $_.Type -eq 'Basic' -and $_.Size -lt 2GB } | ? { (Get-Volume -Partition $_).FileSystemLabel -eq 'Windows' } | Select -First 1
if (-not $p) { "COMPACT FAIL: slim disk not found"; exit 1 }
if (-not $p.DriveLetter) { $p | Add-PartitionAccessPath -AccessPath 'W:\'; $d = 'W' } else { $d = $p.DriveLetter }
$v = Get-Volume -DriveLetter $d; "before: {0:N1} MB used" -f (($v.Size - $v.SizeRemaining) / 1MB)
New-Item -ItemType Directory -Force C:\w500 | Out-Null
cmd /c "compact /c /s:${d}:\ /a /i /exe:lzx * > C:\w500\compact.log 2>&1"
$ex = @("Windows\System32\ntoskrnl.exe", "Windows\System32\winload.efi", "Windows\System32\winload.exe", "Windows\System32\winresume.efi", "Windows\System32\winresume.exe", "Windows\System32\drivers\wof.sys")
foreach ($f in $ex) { if (Test-Path "${d}:\$f") { cmd /c "compact /u /a /exe `"${d}:\$f`" >> C:\w500\compact.log 2>&1" } }
cmd /c "compact /u /s:${d}:\Windows\System32\config /a /i /exe * >> C:\w500\compact.log 2>&1"
if (Test-Path "${d}:\Windows\System32\PlatformManifest") { cmd /c "compact /u /s:${d}:\Windows\System32\PlatformManifest /a /i /exe * >> C:\w500\compact.log 2>&1" }
$v = Get-Volume -DriveLetter $d; "after: {0:N1} MB used, {1:N1} MB free" -f (($v.Size - $v.SizeRemaining) / 1MB), ($v.SizeRemaining / 1MB)
Get-Content C:\w500\compact.log -Tail 3
"COMPACT OK"
