import hivex,sys,collections
h=hivex.Hivex(sys.argv[1]); depth=int(sys.argv[2]); top=int(sys.argv[3]) if len(sys.argv)>3 else 30
tot=collections.Counter()
def walk(n,path,d):
    s=len(h.node_name(n))+80
    for v in h.node_values(n):
        try: s+=h.value_value(v)[1].__len__()+len(h.value_key(v))+24
        except: pass
    for c in h.node_children(n): s+=walk(c,path+[h.node_name(c)],d+1)
    if d==depth: tot["\\".join(path)]+=s
    return s
all_=walk(h.root(),[],0)
print("total approx %.1f MB"%(all_/1e6))
for k,v in tot.most_common(top): print("%7.2f MB  %s"%(v/1e6,k))
