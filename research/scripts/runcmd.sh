#!/bin/bash
# runcmd.sh VMID localfile.cmd  -> uploads to C:\w5run.cmd and runs it via cmd
id=$1; f=$2
pvesh create /nodes/$(hostname)/qemu/$id/agent/file-write --file 'C:\w5run.cmd' --content "$(sed 's/$/\r/' $f)" >/dev/null && /root/win500/c $id 'C:\w5run.cmd'
