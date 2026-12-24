#!/usr/bin/env python3
# qgaput.py VMID localfile 'C:\\guest\\path'  -- chunked upload via raw QGA socket
import socket,json,sys,base64,os
vmid,src,dst=sys.argv[1:4]
s=socket.socket(socket.AF_UNIX); s.connect(os.environ.get("QGA_SOCK","/var/run/qemu-server/%s.qga")%vmid); f=s.makefile("rwb")
def cmd(ex,**a):
    f.write(json.dumps({"execute":ex,"arguments":a} if a else {"execute":ex}).encode()+b"\n"); f.flush()
    while True:
        r=json.loads(f.readline())
        if "return" in r or "error" in r: break
    if "error" in r: raise SystemExit("%s: %s"%(ex,r["error"]))
    return r["return"]
import random; sid=random.randint(1,2**31); cmd("guest-sync",id=sid)
h=cmd("guest-file-open",path=dst,mode="wb")
data=open(src,"rb").read()
for i in range(0,len(data),48000):
    cmd("guest-file-write",handle=h,**{"buf-b64":base64.b64encode(data[i:i+48000]).decode()})
cmd("guest-file-close",handle=h); print("put",len(data),"->",dst)
