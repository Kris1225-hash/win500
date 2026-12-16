import struct,sys
# hivefree.py hive : count used/free cell bytes in regf hbins
d=open(sys.argv[1],"rb").read(); assert d[:4]==b"regf"
off=4096; used=free=0
while off<len(d) and d[off:off+4]==b"hbin":
    sz=struct.unpack_from("<I",d,off+8)[0]; p=off+32
    while p<off+sz:
        c=struct.unpack_from("<i",d,p)[0]
        if c==0: break
        if c<0: used+=-c; p+=-c
        else: free+=c; p+=c
    off+=sz
print("%s: file %.1f MB, used cells %.1f MB, free cells %.1f MB"%(sys.argv[1].split('/')[-1],len(d)/1e6,used/1e6,free/1e6))
