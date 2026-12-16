import sys,re
from Evtx.Evtx import Evtx
# evtx.py file [maxlevel]  -> prints level<=3 events compactly
for f in sys.argv[1:]:
    with Evtx(f) as log:
        for r in log.records():
            x=r.xml()
            lvl=re.search(r'<Level>(\d)</Level>',x); lvl=int(lvl.group(1)) if lvl else 4
            if lvl>3 and lvl!=0: continue
            prov=re.search(r'Provider Name="([^"]+)"',x).group(1); eid=re.search(r'<EventID[^>]*>(\d+)',x).group(1)
            data=" | ".join(m for m in re.findall(r'<Data[^>]*>([^<]*)</Data>',x) if m)[:300]
            print(f.split("/")[-1][:12],lvl,prov[:40],eid,data)
