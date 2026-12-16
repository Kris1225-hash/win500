import sys,collections
depth=int(sys.argv[2]) if len(sys.argv)>2 else 2; flt=sys.argv[3] if len(sys.argv)>3 else ""
g=collections.Counter(); n=collections.Counter()
for l in open(sys.argv[1]):
    s,p=l.rstrip("\n").split("\t")[:2]
    if not p.startswith(flt): continue
    k="/".join(p.strip("/").split("/")[:depth]); g[k]+=int(s); n[k]+=1
for k,v in g.most_common(int(sys.argv[4]) if len(sys.argv)>4 else 40): print("%8.1f MB %5d  %s"%(v/1e6,n[k],k))
print("TOTAL %.1f MB"%(sum(g.values())/1e6))
