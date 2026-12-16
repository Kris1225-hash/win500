#!/bin/bash
# tour.sh VMID prefix  - drive the standard GUI tour, screenshot each step
id=$1; p=${2:-tour}; K=/root/win500/k.sh; S="/root/win500/ss.sh $id"
$K $id -k meta_l; sleep 6; $S $p-01-start; $K $id -k esc; sleep 2
$K $id -k meta_l-e; sleep 6; $S $p-02-explorer; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "C:\\Windows\\System32"; $K $id -k ret; sleep 6; $S $p-03-sys32; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "notepad"; $K $id -k ret; sleep 6; $K $id "hello from 500MB land"; sleep 1; $S $p-04-notepad; $K $id -k alt-f4; sleep 2; $K $id -k alt-n; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "cmd"; $K $id -k ret; sleep 4; $K $id "ver"; $K $id -k ret; $K $id "dir c:\\"; $K $id -k ret; sleep 3; $S $p-05-cmd; $K $id "exit"; $K $id -k ret; sleep 2
$K $id -k ctrl-shift-esc; sleep 6; $S $p-06-taskmgr; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "regedit"; $K $id -k ret; sleep 5; $S $p-07-uac; $K $id -k left; sleep 1; $K $id -k ret; sleep 5; $S $p-08-regedit; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-r; sleep 2; $K $id "control"; $K $id -k ret; sleep 6; $S $p-09-control; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-i; sleep 10; $S $p-10-settings; $K $id -k alt-f4; sleep 2
$K $id -k meta_l-d; sleep 2; $K $id -k shift-f10; sleep 3; $S $p-11-ctx; $K $id -k esc; sleep 1
$K $id -k meta_l-x; sleep 3; $S $p-12-winx; $K $id -k esc; sleep 2
$K $id -k meta_l-l; sleep 6; $S $p-13-lock; sleep 2; $K $id "CHANGEME"; $K $id -k ret; sleep 10; $S $p-14-unlocked
