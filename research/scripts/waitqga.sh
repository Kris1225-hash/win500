#!/bin/bash
# waitqga.sh VMID [maxsec] : wait until qga answers twice 20s apart (skips the first-boot restart)
id=$1; max=${2:-400}; t=0; ok=0
while [ $t -lt $max ]; do
  if qm agent $id ping >/dev/null 2>&1; then ok=$((ok+1)); [ $ok -ge 2 ] && { echo "qga up (${t}s)"; exit 0; }; else ok=0; fi
  sleep 10; t=$((t+10))
done; echo "qga timeout"; exit 1
