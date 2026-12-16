#!/bin/bash
# finalize.sh VMID FINAL_LIST BUILD_LIST : registry finalize + compact hives + drop build-only files
set -e
id=$1; FINAL=$2; BUILD=$3; W=/root/win500; SC=${SC:-/tmp/w500}; mkdir -p $SC; cd $W
DEV=/dev/pve/vm-$id-disk-1
qm stop $id >/dev/null 2>&1 || true
TL=$(losetup -fP -r --show $DEV); ntfs-3g -o ro ${TL}p2 /mnt/tgt
cp /mnt/tgt/Windows/System32/config/SOFTWARE /mnt/tgt/Windows/System32/config/SYSTEM /mnt/tgt/Windows/System32/config/DRIVERS $SC/
SID=$(ls /mnt/tgt/Windows/System32/config/ >/dev/null; python3 -c "
import hivex;h=hivex.Hivex('$SC/SOFTWARE');n=h.root()
for k in ['Microsoft','Windows NT','CurrentVersion','ProfileList']: n=h.node_get_child(n,k)
for c in h.node_children(n):
  nm=h.node_name(c)
  if nm.endswith('-1000'): print(nm)")
umount /mnt/tgt; losetup -d $TL
python3 genreg.py $SC/SOFTWARE $SC/SYSTEM $FINAL $SC/fin.reg
cp $SC/fin.reg $SC/fin_all.reg
python3 $W/regfilter.py $SC/fin.reg "${FINFILTER:-trees,fonts,svc}"
rm -f $SC/winners.reg $SC/regdel.lst
[ -z "$NOWINNERS" ] && python3 $W/mkwinners.py $SC/SOFTWARE $FINAL $SC/winners.reg
[ -z "$NOREGDEL" ] && python3 $W/mkregdel.py $SC/fin_all.reg $SC/winners.reg $SC/regdel.lst
[ -z "$NOREGDEL" ] && [ -z "$NODRVDEL" ] && python3 $W/mkdrvdel.py $SC/SYSTEM $SC/DRIVERS $FINAL $SC/drvdel.lst && cat $SC/drvdel.lst >> $SC/regdel.lst
cat > $SC/fin.cmd <<EOC
@echo off
reg add "HKU\\$SID\\Console\\%%%%Startup" /v DelegationConsole /d {B23D10C0-E52E-411E-9D5B-C09FDF709C7D} /f
reg add "HKU\\$SID\\Console\\%%%%Startup" /v DelegationTerminal /d {B23D10C0-E52E-411E-9D5B-C09FDF709C7D} /f
reg add "HKLM\\SOFTWARE\\Microsoft\\Windows\\Windows Error Reporting" /v Disabled /t REG_DWORD /d 1 /f
if exist C:\\Windows\\System32\\w5shell.exe reg add "HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon" /v Shell /d w5shell.exe /f
reg add "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System" /v ConsentPromptBehaviorAdmin /t REG_DWORD /d 0 /f
reg add "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System" /v PromptOnSecureDesktop /t REG_DWORD /d 0 /f
reg add "HKU\\$SID\\Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System" /v DisableLockWorkstation /t REG_DWORD /d 1 /f
reg add "HKLM\\SOFTWARE\\Policies\\Microsoft\\Windows\\Personalization" /v NoLockScreen /t REG_DWORD /d 1 /f
for %%G in ({f874310e-b6b7-47dc-bc84-b9e6b38f5903} {e88865ea-0e1c-4e20-9aa6-edcd0212c87c} {018D5C66-4533-4307-9B53-224DE2ED1FE6}) do reg add "HKU\\${SID}_Classes\\CLSID\\%%G" /v System.IsPinnedToNameSpaceTree /t REG_DWORD /d 0 /f
for %%V in (opennewwindow) do reg add "HKU\\${SID}_Classes\\Folder\\shell\\%%V\\command" /ve /d "\\"C:\\Windows\\explorer.exe\\" \\"%%1\\"" /f
for %%V in (opennewwindow) do reg add "HKU\\${SID}_Classes\\Folder\\shell\\%%V\\command" /v DelegateExecute /d "" /f
reg add "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ReserveManager" /v ShippedWithReserves /t REG_DWORD /d 0 /f
reg add "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ReserveManager" /v PassedPolicy /t REG_DWORD /d 0 /f
for %%L in (Diagtrack-Listener LwtNetLog NetCore RadioMgr ReadyBoot WdiContextLog WiFiSession Microsoft-Windows-Rdp-Graphics-RdpIdd-Trace NtfsLog ReFSLog DefenderApiLogger DefenderAuditLogger CimFSUnionFS-Filter DiagLog) do reg add "HKLM\\SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\%%L" /v Start /t REG_DWORD /d 0 /f
for %%L in (Application System Security Setup) do reg add "HKLM\\SOFTWARE\\Policies\\Microsoft\\Windows\\EventLog\\%%L" /v MaxSize /t REG_DWORD /d 1024 /f
del /f /q "C:\\Users\\user\\AppData\\Local\\Microsoft\\WindowsApps\\notepad.exe" "C:\\Users\\Public\\Desktop\\Microsoft Edge.lnk" 2>nul
reg query HKLM\\DRIVERS >nul 2>nul || reg load HKLM\\DRIVERS C:\\Windows\\System32\\config\\DRIVERS
if exist C:\\regdel.lst C:\\Windows\\regdel.exe C:\\regdel.lst
if exist C:\\regdel.lst del C:\\regdel.lst
mkdir C:\\hv 2>nul
del /q C:\\hv\\* 2>nul
reg save HKLM\\SOFTWARE C:\\hv\\SOFTWARE /y
reg save HKLM\\SYSTEM C:\\hv\\SYSTEM /y
reg save HKU\\.DEFAULT C:\\hv\\DEFAULT /y
reg save HKU\\$SID C:\\hv\\NTUSER.DAT /y
reg save HKU\\${SID}_Classes C:\\hv\\UsrClass.dat /y
reg save HKLM\\DRIVERS C:\\hv\\DRIVERS /y
dir C:\\hv
EOC
qm start $id; ok=0
for try in 1 2 3; do
  timeout 500 ./waitqga.sh $id 480 >/dev/null; sleep 30
  python3 qgaput.py $id $SC/fin.reg 'C:\fin.reg' >/dev/null || { echo "fin.reg upload failed (try $try)"; continue; }
  [ -f $SC/regdel.lst ] && { python3 qgaput.py $id $W/regdel.exe 'C:\Windows\regdel.exe' >/dev/null && python3 qgaput.py $id $SC/regdel.lst 'C:\regdel.lst' >/dev/null || continue; }
  ./runcmd.sh $id $SC/fin.cmd | grep -v -E '^\s*$|completed successfully' || true
  if ./c $id 'if exist C:\hv\SOFTWARE echo HVOK' 2>/dev/null | grep -q HVOK; then ok=1; break; fi
  echo "fin.cmd try $try did not produce C:\hv\SOFTWARE, retrying"
done
[ $ok = 1 ] || { echo "FINALIZE ABORT: fin.cmd never succeeded"; qm stop $id; exit 1; }
qm shutdown $id --timeout 300
TL=$(losetup -fP --show $DEV); ntfs-3g ${TL}p2 /mnt/tgt; C=/mnt/tgt/Windows/System32/config
[ -s /mnt/tgt/hv/SOFTWARE ] || { echo "FINALIZE ABORT: no reg-saved hives, refusing to hivex-edit live hives"; umount /mnt/tgt; losetup -d $TL; exit 1; }
for hv in SOFTWARE SYSTEM DEFAULT DRIVERS; do
  [ -s /mnt/tgt/hv/$hv ] && { mv -f /mnt/tgt/hv/$hv $C/$hv; rm -f $C/$hv.LOG1 $C/$hv.LOG2 $C/$hv.LOG; rm -f $C/$hv{*}.TM.blf $C/$hv{*}.TMContainer*; }
done
U=/mnt/tgt/Users/user; [ -s /mnt/tgt/hv/NTUSER.DAT ] && { mv -f /mnt/tgt/hv/NTUSER.DAT $U/NTUSER.DAT; rm -f $U/ntuser.dat.LOG1 $U/ntuser.dat.LOG2 $U/NTUSER.DAT.LOG* $U/NTUSER.DAT{*}; }
UC=$U/AppData/Local/Microsoft/Windows; [ -s /mnt/tgt/hv/UsrClass.dat ] && { mv -f /mnt/tgt/hv/UsrClass.dat $UC/UsrClass.dat; rm -f $UC/UsrClass.dat.LOG1 $UC/UsrClass.dat.LOG2 $UC/UsrClass.dat{*}; }
python3 $W/hiveprune.py $C/SOFTWARE 'HKEY_LOCAL_MACHINE\SOFTWARE' $SC/fin.reg
python3 $W/hiveprune.py $C/SYSTEM 'HKEY_LOCAL_MACHINE\SYSTEM' $SC/fin.reg 'CurrentControlSet=ControlSet001'
for hv in DEFAULT; do python3 $W/hiveprune.py $C/$hv 'HKEY_NONE' $SC/fin.reg >/dev/null; done
python3 $W/hiveprune.py $U/NTUSER.DAT 'HKEY_NONE' $SC/fin.reg >/dev/null
python3 $W/curslim.py /mnt/tgt
rm -rf /mnt/tgt/hv /mnt/tgt/fin.reg /mnt/tgt/w5run.cmd /mnt/tgt/Windows/regdel.exe /mnt/tgt/regdel.lst $C/TxR/* $C/RegBack/* 2>/dev/null || true
comm -13 <(tr 'A-Z' 'a-z' < $FINAL | sort -u) <(tr 'A-Z' 'a-z' < $BUILD | sort -u) > $SC/buildonly.txt
python3 - $SC/buildonly.txt <<'EOP'
import os,sys
n=0
for l in open(sys.argv[1]):
    p=l.strip()
    # case-insensitive locate
    cur="/mnt/tgt"; ok=True
    for part in p.strip("/").split("/"):
        try: m=[x for x in os.listdir(cur) if x.lower()==part]
        except Exception: ok=False; break
        if not m: ok=False; break
        cur=os.path.join(cur,m[0])
    if ok and os.path.isfile(cur): os.unlink(cur); n+=1
print("removed build-only files:",n)
EOP
ls -la $C | awk '{print $5,$9}' | sort -n | tail -8
df -B1 /mnt/tgt | awk 'NR==2{printf "NTFS used after finalize: %.1f MB\n",$3/1e6}'
umount /mnt/tgt; losetup -d $TL
