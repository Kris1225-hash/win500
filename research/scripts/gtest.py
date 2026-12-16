#!/usr/bin/env python3
# gtest.py RUNNAME candidates.txt [groupsize]  -- adaptive group testing on workers 980-983
# result: /mnt/hdd/win500/gt/RUNNAME/{removable,needed}.txt ; each test also accumulates already-proven removables
import sys,os,subprocess,threading,queue,json,time
run,cand=sys.argv[1],sys.argv[2]; gsz=int(sys.argv[3]) if len(sys.argv)>3 else 8
WORKERS=[int(x) for x in os.environ.get("WORKERS","980,981,982,983,984,985").split(",")]; D="/mnt/hdd/win500/gt/"+run; os.makedirs(D,exist_ok=True)
items=[l.strip() for l in open(cand) if l.strip()]
removable=set(); needed=set(); lock=threading.Lock(); log=open(D+"/log.txt","a")
q=queue.Queue(); pending=[0]; cnt=[0]
def submit(g):
    with lock: pending[0]+=1
    q.put(g)
def run_test(w,g):
    with lock: cnt[0]+=1; n="%s-%04d"%(run,cnt[0])
    lst=D+"/"+n+".txt"; open(lst,"w").write("\n".join(g))
    subprocess.run(["/root/win500/ptest.sh",str(w),n,lst],capture_output=True,timeout=1500)
    try: v=open("/mnt/hdd/win500/pt/%s/verdict"%n).read()
    except: v="FAIL noverdict"
    return v.startswith("PASS"),v
def worker(w):
    while True:
        g=q.get()
        if g is None: break
        ok,v=run_test(w,g)
        with lock:
            log.write("%s %d %s %s\n"%(time.strftime("%H:%M:%S"),len(g),"PASS" if ok else "FAIL",v[:150].strip())); log.flush()
            if ok: removable.update(g)
            elif len(g)==1: needed.update(g)
        if not ok and len(g)>1:
            h=len(g)//2; submit(g[:h]); submit(g[h:])
        with lock:
            pending[0]-=1
            open(D+"/removable.txt","w").write("\n".join(sorted(removable)))
            open(D+"/needed.txt","w").write("\n".join(sorted(needed)))
if gsz==0:
    for line in items: submit([x for x in line.split("\t") if x])
else:
    for i in range(0,len(items),gsz): submit(items[i:i+gsz])
th=[threading.Thread(target=worker,args=(w,),daemon=True) for w in WORKERS]
[t.start() for t in th]
while True:
    time.sleep(5)
    with lock:
        if pending[0]==0: break
for _ in th: q.put(None)
open(D+"/DONE","w").write("removable %d needed %d tests %d\n"%(len(removable),len(needed),cnt[0]))
