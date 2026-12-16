import hivex,sys,re,json,os
# genreg.py SOFTWARE SYSTEM keep_files.txt out.reg  -> deletion/disable .reg for the slim image
S,Y,kf,out=sys.argv[1:5]
keep={l.strip().lower() for l in open(kf) if l.strip()}
def resolve(p):
    if not p: return None
    p=p.strip().strip('"').split('"')[0].strip()
    p=re.sub(r'(?i)%(systemroot|windir)%','C:\\\\Windows',p); p=re.sub(r'(?i)%programfiles%','C:\\\\Program Files',p)
    p=re.sub(r'(?i)^\\systemroot\\','C:\\\\Windows\\\\',p); p=re.sub(r'(?i)^system32\\','C:\\\\Windows\\\\System32\\\\',p)
    p=re.sub(r'(?i)^\\\?\?\\','',p)
    m=re.match(r'(?i)^([a-z]:\\[^,]*?\.(dll|exe|sys|ocx|cpl|drv|ax|tlb|winmd))',p)
    if m: p=m.group(1)
    elif re.match(r'(?i)^[\w.\-]+\.(dll|exe|ocx|cpl|drv|ax)$',p): p="C:\\Windows\\System32\\"+p
    else: return None
    return "/"+p[3:].replace("\\","/").lower() if p[1]==":" else None
def exists(p):
    r=resolve(p); return None if r is None else (r in keep)
lines=["Windows Registry Editor Version 5.00",""]
def sval(h,n,name):
    for v in h.node_values(n):
        if h.value_key(v).lower()==name.lower():
            try: return h.value_string(v)
            except: return None
    return None
# --- SOFTWARE
h=hivex.Hivex(S); R="HKEY_LOCAL_MACHINE\\SOFTWARE"
def child(n,*names):
    for nm in names:
        n=h.node_get_child(n,nm)
        if n is None: return None
    return n
for k in ["Microsoft\\Windows\\CurrentVersion\\Component Based Servicing","WOW6432Node","Classes\\WOW6432Node",
          "Microsoft\\.NETFramework\\v2.0.50727\\NGenService","Microsoft\\.NETFramework\\NGenQueue","Microsoft\\Windows\\CurrentVersion\\SideBySide\\Winners\\_DISABLED_"]:
    if child(h.root(),*k.split("\\")): lines.append("[-%s\\%s]"%(R,k))
cl=child(h.root(),"Classes","CLSID"); dead=set(); n_cls=0
for c in h.node_children(cl):
    ip=child(c,"InprocServer32"); ls=child(c,"LocalServer32")
    if ls is not None or sval(h,c,"AppID"): continue
    if ip is None: continue
    e=exists(sval(h,ip,""))
    if e is False: dead.add(h.node_name(c).lower()); lines.append("[-%s\\Classes\\CLSID\\%s]"%(R,h.node_name(c))); n_cls+=1
it=child(h.root(),"Classes","Interface"); n_if=0
for i in h.node_children(it):
    ps=child(i,"ProxyStubClsid32")
    if ps is None: continue
    if child(i,"TypeLib") is not None: continue
    cls=(sval(h,ps,"") or "").lower()
    if cls in dead: lines.append("[-%s\\Classes\\Interface\\%s]"%(R,h.node_name(i))); n_if+=1
ac=child(h.root(),"Microsoft","WindowsRuntime","ActivatableClassId"); n_ac=0
for c in h.node_children(ac):
    dp=sval(h,c,"DllPath")
    if dp and exists(dp) is False: lines.append("[-%s\\Microsoft\\WindowsRuntime\\ActivatableClassId\\%s]"%(R,h.node_name(c))); n_ac+=1
fk=child(h.root(),"Microsoft","Windows NT","CurrentVersion","Fonts"); n_f=0
if fk is not None:
    fl=["[%s\\Microsoft\\Windows NT\\CurrentVersion\\Fonts]"%R]
    for v in h.node_values(fk):
        try: f=h.value_string(v)
        except: continue
        p=f if ("\\" in f) else "C:\\Windows\\Fonts\\"+f
        if ("/"+p[3:].replace("\\","/").lower()) not in keep:
            fl.append('"%s"=-'%h.value_key(v).replace("\\","\\\\").replace('"','\\"')); n_f+=1
    lines+=fl
# --- SYSTEM services
y=hivex.Hivex(Y); sv=y.node_get_child(y.node_get_child(y.root(),"ControlSet001"),"Services"); n_s=0
sl=[]
for n in y.node_children(sv):
    vals={y.value_key(v):v for v in y.node_values(n)}
    if "Start" not in vals or y.value_dword(vals["Start"])==4: continue
    ip=y.value_string(vals["ImagePath"]) if "ImagePath" in vals else None
    par=y.node_get_child(n,"Parameters"); sd=None
    if par is not None:
        for v in y.node_values(par):
            if y.value_key(v)=="ServiceDll":
                try: sd=y.value_string(v)
                except: pass
    t=y.value_dword(vals["Type"]) if "Type" in vals else 0
    if t in (1,2) and ip is None: ip="System32\\drivers\\%s.sys"%y.node_name(n)
    target=sd or ip
    if target is None: continue
    if t not in (1,2) and not os.environ.get("GENREG_ALLSVC"): continue  # only kernel/fs drivers: disabling Win32 services broke autologon (v6)
    if exists(target) is False:
        sl.append("[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\%s]\n\"Start\"=dword:00000004"%y.node_name(n)); n_s+=1
lines+=sl
open(out,"w",encoding="utf-16").write("\r\n".join(lines)+"\r\n")
print("CLSID %d  Interface %d  WinRT %d  fonts %d  services->disabled %d"%(n_cls,n_if,n_ac,n_f,n_s))
