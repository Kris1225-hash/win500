import sys,re
from Evtx.Evtx import Evtx
# evpop.py System.evtx -> popups + SCM errors (any level)
for f in sys.argv[1:]:
    with Evtx(f) as log:
        for r in log.records():
            x=r.xml(); prov=re.search(r'Provider Name="([^"]+)"',x).group(1); eid=re.search(r'<EventID[^>]*>(\d+)',x).group(1)
            if prov=="Application Popup" or (prov=="Service Control Manager" and eid in ("7000","7023","7024","7031","7034","7001")):
                print(prov,eid," | ".join(m for m in re.findall(r'<Data[^>]*>([^<]*)</Data>',x) if m)[:200])
