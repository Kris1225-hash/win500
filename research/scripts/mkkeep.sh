#!/bin/bash
# mkkeep.sh CFG CATSFILE OUTLIST : two-pass keep (without catroot -> needed cats -> with cats)
cd /root/win500; rm -f $2; python3 build_keep.py $1 >/dev/null; python3 cathash.py /mnt/w5 keep_files.txt > $2 2>/tmp/w500/cat.err; python3 build_keep.py $1 | tail -1; cp keep_files.txt $3; cat /tmp/w500/cat.err | tail -1
