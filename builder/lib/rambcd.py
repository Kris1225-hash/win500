#!/usr/bin/env python3
"""rambcd.py BCD... : turn the ISO's setup BCDs (ramdisk boot of \\sources\\boot.wim) into win500's. No menu, no memtest."""
import struct, sys
import hivex
MGR, OS, MEM = "{9dea862c-5cdd-4e70-acc1-f32b344d4795}", "{7619dcc9-fafe-11d9-b411-000476eba25f}", "{b2721d73-1db4-4c62-bf78-c548a880142d}"
for path in sys.argv[1:]:
    h = hivex.Hivex(path, write=True); objs = h.node_get_child(h.root(), "Objects")
    def elem(obj, e): return h.node_get_child(h.node_get_child(h.node_get_child(objs, obj), "Elements"), e)
    if h.node_get_child(objs, OS) is None: sys.exit("rambcd: %s has no setup boot entry" % path)
    h.node_set_value(elem(OS, "12000004"), {"key": "Element", "t": 1, "value": "win500 (from RAM)\0".encode("utf-16-le")})
    h.node_set_value(elem(MGR, "25000004"), {"key": "Element", "t": 3, "value": struct.pack("<Q", 0)})
    t = elem(MGR, "24000010")
    if t is not None: h.node_delete_child(t)
    if h.node_get_child(objs, MEM) is not None: h.node_delete_child(h.node_get_child(objs, MEM))
    h.commit(path)
