import json,subprocess,sys,copy,re
# whatif.py cfg.json cand1 cand2 ... : size of keep set with each candidate dropped (alone) and all together
base=json.load(open(sys.argv[1])); cands=sys.argv[2:]
def size(cfg):
    json.dump(cfg,open("/tmp/w500/wi.json","w"))
    out=subprocess.run(["python3","build_keep.py","/tmp/w500/wi.json"],capture_output=True,text=True).stdout
    return float(re.search(r'unique bytes ([\d.]+)',out).group(1))
b=size(base); print("base %.1f"%b)
for c in cands:
    x=copy.deepcopy(base); x["drop_procs"]=x["drop_procs"]+[c]; print("%-35s -%.1f MB"%(c,b-size(x)))
x=copy.deepcopy(base); x["drop_procs"]+=cands; t=size(x); print("ALL: %.1f MB (-%.1f)"%(t,b-t))
