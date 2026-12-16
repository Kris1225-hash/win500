#!/bin/bash
# ss.sh VMID name -> /root/win500/shots/name.png
id=$1; n=${2:-$(date +%H%M%S)}
f=/root/win500/shots/$n
echo "screendump $f.ppm" | qm monitor $id >/dev/null && python3 -c "import sys;from PIL import Image;i=Image.open(sys.argv[1]);i.thumbnail((1024,1024));i.save(sys.argv[2])" $f.ppm $f.png && rm -f $f.ppm && true
