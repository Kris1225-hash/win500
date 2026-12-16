#!/bin/bash
# k.sh VMID "text"  -> types text via sendkey ; k.sh VMID -k key [key...]
id=$1; shift
if [ "$1" = "-k" ]; then shift; for k in "$@"; do qm sendkey $id $k; sleep 0.3; done; exit; fi
s="$*"
for ((i=0;i<${#s};i++)); do c="${s:$i:1}"
 case "$c" in
  [a-z0-9]) k=$c;; [A-Z]) k="shift-${c,,}";; " ") k=spc;; ".") k=dot;; "\\") k=less;; ":") k=shift-semicolon;;
  "-") k=minus;; "/") k=slash;; "!") k=shift-1;; "_") k=shift-minus;; "=") k=equal;; ",") k=comma;; ";") k=semicolon;;
  "'") k=apostrophe;; '"') k=shift-apostrophe;; "*") k=shift-8;; ">") k=shift-dot;; "<") k=shift-comma;; "|") k=shift-less;;
  *) echo "nokey $c"; continue;; esac
 qm sendkey $id $k; done
