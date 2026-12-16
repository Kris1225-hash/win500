#!/bin/bash
# kd.sh start|log|stop  - kernel debugger in VM 198 attached to VM 197 COM1 via socat
case $1 in
start)
  printf '%s\n' "${KDCMDS:-b;.reload;!analyze -v;.echo ==PROC==;!process -1 7;.echo ==STACK==;kv 30;.echo ==DONE==}" | tr ';' '\n' > /tmp/w500/cmds.in
  pvesh create /nodes/$(hostname)/qemu/198/agent/file-write --file 'C:\dbg\cmds.in' --content "$(cat /tmp/w500/cmds.in)" >/dev/null
  pkill -f 'socat.*197.serial0' ; sleep 0.5
  /root/win500/g 198 'Get-Process kd -ea 0 | Stop-Process -Force; Remove-Item C:\dbg\kd.log -ea 0
  Set-Content C:\dbg\kdcmds.txt ((Get-Content C:\dbg\cmds.in -ea 0) -join "`r`n") -Encoding ascii
  $c="cmd /c C:\dbg\x64\amd64\kd.exe -k com:port=COM1,baud=115200,reconnect -y srv*C:\sym*https://msdl.microsoft.com/download/symbols < C:\dbg\kdcmds.txt > C:\dbg\kd.log 2>&1"
  (Invoke-CimMethod Win32_Process -MethodName Create -Arguments @{CommandLine=$c}).ReturnValue; "kd started"'
  nohup socat UNIX-CONNECT:/var/run/qemu-server/197.serial0 UNIX-CONNECT:/var/run/qemu-server/198.serial0 >/dev/null 2>&1 &
  echo socat $! ;;
log) /root/win500/g 198 'Get-Content C:\dbg\kd.log -ea 0 | Select-Object -Last '${2:-80} ;;
stop) pkill -f 'socat.*197.serial0'; /root/win500/g 198 'Get-Process kd -ea 0 | Stop-Process -Force' ;;
esac
