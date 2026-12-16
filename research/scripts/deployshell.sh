#!/bin/bash
# deployshell.sh VMID : push w5shell.exe to a running VM (rename trick) and reboot
id=$1; cd /root/win500
python3 qgaput.py $id w5shell/w5shell.exe 'C:\Windows\System32\w5shell.new' >/dev/null
printf '@echo off\r\ncd /d C:\\Windows\\System32\r\ndel w5shell.old 2>nul\r\nmove /y w5shell.exe w5shell.old >nul\r\nmove /y w5shell.new w5shell.exe >nul\r\ndir w5shell.*\r\n' > /tmp/w500/dep.cmd
./runcmd.sh $id /tmp/w500/dep.cmd | grep w5shell
qm reboot $id; sleep 30; timeout 400 ./waitqga.sh $id 380
