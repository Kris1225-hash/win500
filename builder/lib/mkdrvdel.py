#!/usr/bin/env python3
# mkdrvdel.py SYSTEM DRIVERS keep_list out.lst : dead DriverDatabase entries (packages not in FileRepository and not used by an installed device) + firewall rules
import hivex,sys,re
Y,D,kl,out=sys.argv[1:5]
keep=[l.strip().lower() for l in open(kl) if l.strip()]
repo={m.group(1) for k in keep for m in [re.search(r'/driverstore/filerepository/([^/]+)/',k)] if m}
y=hivex.Hivex(Y); r=y.root(); cs=y.node_get_child(r,"ControlSet001")
def val(h,n,name):
    for v in h.node_values(n):
        if h.value_key(v).lower()==name.lower():
            try: return h.value_string(v)
            except: return None
used=set()
cls=y.node_get_child(y.node_get_child(cs,"Control"),"Class")
for g in y.node_children(cls):
    for inst in y.node_children(g):
        ip=val(y,inst,"InfPath")
        if ip: used.add(ip.lower())
# oemNN.inf -> package mapping via DriverInfFiles
def dd_paths(h,root,prefix):
    res=[]
    dd=h.node_get_child(root,"DriverDatabase")
    if dd is None: return res
    pk=h.node_get_child(dd,"DriverPackages"); inf=h.node_get_child(dd,"DriverInfFiles"); dev=h.node_get_child(dd,"DeviceIds")
    keeppk=set()
    infmap={}
    if inf is not None:
        for c in h.node_children(inf):
            for v in h.node_values(c):
                if h.value_key(v)=="":
                    raw=h.value_value(v)[1].decode("utf-16-le","ignore")
                    infmap[h.node_name(c).lower()]=[x.lower() for x in raw.split("\x00") if x]
    for i in used:
        for p in infmap.get(i,[]): keeppk.add(p)
    dead=set()
    if pk is not None:
        for c in h.node_children(pk):
            n=h.node_name(c).lower()
            if n in repo or n in keeppk or n.split("_")[0] in used: continue
            dead.add(n); res.append(prefix+"\\DriverDatabase\\DriverPackages\\"+h.node_name(c))
    if inf is not None:
        for c in h.node_children(inf):
            n=h.node_name(c).lower()
            if n in used: continue
            ps=infmap.get(n,[])
            if ps and all(p in dead for p in ps): res.append(prefix+"\\DriverDatabase\\DriverInfFiles\\"+h.node_name(c))
    if dev is not None:
        stack=[(dev,prefix+"\\DriverDatabase\\DeviceIds")]
        while stack:
            n,pth=stack.pop()
            for c in h.node_children(n):
                cp=pth+"\\"+h.node_name(c)
                vals=[h.value_key(v).lower() for v in h.node_values(c)]
                infs=[v for v in vals if v.endswith(".inf")]
                if h.node_children(c): stack.append((c,cp)); continue
                if infs and all(v not in used and not any(p not in dead for p in infmap.get(v,[v])) for v in infs): res.append(cp)
    return res
res=dd_paths(y,r,"HKEY_LOCAL_MACHINE\\SYSTEM")
fw="HKEY_LOCAL_MACHINE\\SYSTEM\\ControlSet001\\Services\\SharedAccess\\Parameters\\FirewallPolicy"
res+=[fw+"\\FirewallRules",fw+"\\RestrictedServices"]
d=hivex.Hivex(D); res+=dd_paths(d,d.root(),"HKEY_LOCAL_MACHINE\\DRIVERS")
open(out,"w").write("\n".join(res)+"\n")
print("mkdrvdel: repo %d used-infs %d -> %d keys"%(len(repo),len(used),len(res)))
