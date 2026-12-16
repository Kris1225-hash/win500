# prep.ps1 - turns a fresh unattended Windows 11 install into the win500 "bench".
# Runs inside the bench VM as SYSTEM (via the QEMU guest agent). Args: -User NAME -Pass PASSWORD
# This is exactly what the original bench (VM 196) got, in the same order.
param([string]$User, [string]$Pass)
$ErrorActionPreference = "Continue"; $ProgressPreference = "SilentlyContinue"
function step($m) { "[prep] $m" }

# 1. inbox apps: keep only what the shell/OOBE/XAML stack still needs
$keep = "StartMenuExperienceHost|ShellExperienceHost|Windows.Search|CBS|Client.CBS|immersivecontrolpanel|SecHealthUI|LockApp|CloudExperienceHost|AAD.BrokerPlugin|AccountsControl|UI.Xaml|VCLibs|WindowsAppRuntime|NET.Native|DesktopAppInstaller|Notepad|WindowsTerminal|Paint|Windows.Photos"
$n = 0; Get-AppxProvisionedPackage -Online | ? { $_.DisplayName -notmatch $keep } | % { Remove-AppxProvisionedPackage -Online -PackageName $_.PackageName -ErrorAction SilentlyContinue | Out-Null; $n++ }
step "deprovisioned $n appx"
$n = 0; Get-AppxPackage -AllUsers | ? { $_.Name -notmatch $keep -and -not $_.NonRemovable } | % { try { Remove-AppxPackage -Package $_.PackageFullName -AllUsers -ErrorAction Stop; $n++ } catch {} }
step "removed $n appx"

# 2. scheduled tasks + background services off
Get-ScheduledTask | ? State -ne Disabled | % { try { Disable-ScheduledTask -InputObject $_ -ErrorAction Stop | Out-Null } catch {} }
step ("tasks still enabled: " + (Get-ScheduledTask | ? State -ne Disabled | measure).Count)
foreach ($s in "wuauserv","UsoSvc","DiagTrack","dmwappushservice","SysMain","WSearch","Spooler","WerSvc","MapsBroker","lfsvc","edgeupdate","edgeupdatem","DoSvc","BITS","InstallService","PcaSvc","TrkWks","wisvc","RetailDemo","XblAuthManager","XblGameSave","XboxNetApiSvc","XboxGipSvc","WpnService","CDPSvc","diagsvc","DPS","WdiServiceHost","WdiSystemHost") {
  Set-Service $s -StartupType Disabled -ErrorAction SilentlyContinue }
powercfg /h off
Remove-ItemProperty HKLM:\Software\Microsoft\Windows\CurrentVersion\Run -Name SecurityHealth -ErrorAction SilentlyContinue
step "services/tasks/hiberfile done"

# 3. setup may have installed CompactOS: the manifest sizes assume uncompressed files
$t = Measure-Command { compact /compactos:never | Out-Null }
step ("compactos:never took {0:N0}s" -f $t.TotalSeconds)

# 4. permanent autologon + quiet Win11 taskbar for the user
$sid = (New-Object System.Security.Principal.NTAccount($User)).Translate([System.Security.Principal.SecurityIdentifier]).Value
$w = "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Winlogon"
reg add $w /v AutoAdminLogon /d 1 /f | Out-Null
reg add $w /v DefaultUserName /d $User /f | Out-Null
reg add $w /v DefaultPassword /d $Pass /f | Out-Null
reg delete $w /v AutoLogonCount /f 2>$null | Out-Null
reg add "HKU\$sid\Software\Microsoft\Windows\CurrentVersion\Search" /v SearchboxTaskbarMode /t REG_DWORD /d 0 /f | Out-Null
reg add "HKU\$sid\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced" /v ShowTaskViewButton /t REG_DWORD /d 0 /f | Out-Null
reg delete "HKU\$sid\Software\Microsoft\Windows\CurrentVersion\Run" /v OneDrive /f 2>$null | Out-Null
step "autologon for $User ($sid)"

# 5. a boot configuration for the slim disk: no recovery, no memtest, no timeout.
#    (the slim disk clones this disk's GPT GUIDs, so the device entries stay valid)
New-Item -ItemType Directory -Force C:\w500 | Out-Null
Remove-Item C:\w500\BCD.clean* -Force -ErrorAction SilentlyContinue
bcdedit /export C:\w500\BCD.clean | Out-Null
$s = "/store", "C:\w500\BCD.clean"
$def = ((bcdedit @s /enum "{default}" /v) -match "^identifier" -replace "identifier\s+", "").Trim()
bcdedit @s /deletevalue "{default}" recoverysequence | Out-Null
bcdedit @s /set "{default}" recoveryenabled no | Out-Null
bcdedit @s /set "{default}" bootstatuspolicy IgnoreAllFailures | Out-Null
$blocks = ((bcdedit @s /enum all /v) -join "`n") -split "`n\s*`n"
foreach ($b in $blocks) {
  if ($b -match "identifier\s+(\{[0-9a-fA-F-]+\})") { $id = $matches[1] } else { continue }
  if ($id -eq $def -or $b -match "^\s*(Windows|Firmware) Boot Manager") { continue }
  if ($b -match "(?i)winre|Windows Recovery|ramdisk|Resume from Hibernate|hiberfil") { bcdedit @s /delete $id /f | Out-Null; step "bcd: deleted $id" }
}
bcdedit @s /delete "{memdiag}" /f 2>$null | Out-Null
bcdedit @s /set "{bootmgr}" timeout 0 | Out-Null
step ("bcd entries left: " + (((bcdedit @s /enum all) -match "^identifier").Count))
"PREP OK"
