#!/usr/bin/env python3
# mkwinners.py SOFTWARE_hive keep_list out.reg : .reg (UTF-16) deleting SideBySide\Winners keys for assemblies whose manifest is not kept
import hivex,sys,re,os
hf,kl,out=sys.argv[1:4]
keep=set()
for l in open(kl):
    f=os.path.basename(l.strip()).lower()
    m=re.match(r'^([a-z0-9]+)_(.+?)_([0-9a-f]{16})_[\d.]+_([^_]+)_[0-9a-f]{16}\.manifest$',f)
    if "/winsxs/manifests/" in l.lower() and m: keep.add((m.group(2),m.group(3),m.group(4)))
h=hivex.Hivex(hf); n=h.root()
for k in "Microsoft\\Windows\\CurrentVersion\\SideBySide\\Winners".split("\\"): n=h.node_get_child(n,k)
R="HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SideBySide\\Winners\\"
lines=["Windows Registry Editor Version 5.00",""]; kept=0
for c in h.node_children(n):
    nm=h.node_name(c)
    m=re.match(r'^([a-z0-9]+)_(.+?)_([0-9a-f]{16})_([^_]+)_[0-9a-f]{16}$',nm.lower())
    if m and (m.group(2),m.group(3),m.group(4)) in keep: kept+=1; continue
    lines.append("[-"+R+nm+"]")
open(out,"w",encoding="utf-16").write("\r\n".join(lines)+"\r\n")
print("mkwinners: keepset %d kept %d delete %d"%(len(keep),kept,len(lines)-2))
