#!/usr/bin/env python3
# svcrevert.py MOUNTPOINT : set Start of every service with Start=4 back to the bench value (if bench had <4)
import hivex,sys,os
mp=sys.argv[1]; hf=mp+"/Windows/System32/config/SYSTEM"
b=hivex.Hivex("/mnt/w5b/Windows/System32/config/SYSTEM"); h=hivex.Hivex(hf,write=True)
def svc(hv):
    n=hv.root()
    for k in ("ControlSet001","Services"): n=hv.node_get_child(n,k)
    return n
def start(hv,node):
    for v in hv.node_values(node):
        if hv.value_key(v)=="Start": return int.from_bytes(hv.value_value(v)[1][:4],"little")
bs=svc(b); ts=svc(h); n=0
for c in h.node_children(ts):
    nm=h.node_name(c)
    if start(h,c)!=4: continue
    bc=b.node_get_child(bs,nm)
    if bc is None: continue
    st=start(b,bc)
    if st is not None and st<4:
        h.node_set_value(c,{"key":"Start","t":4,"value":st.to_bytes(4,"little")}); n+=1
h.commit(None)
for f in os.listdir(os.path.dirname(hf)):
    if f.upper().startswith("SYSTEM.LOG"): os.unlink(os.path.join(os.path.dirname(hf),f))
print("svcrevert:",n)
