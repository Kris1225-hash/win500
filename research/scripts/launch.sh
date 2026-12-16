#!/bin/bash
# launch.sh WORKER NAME LIST [PRECMD]  -- detached ptest
cd /root/win500; PRECMD="$4" setsid nohup ./ptest.sh $1 $2 $3 > /mnt/hdd/win500/pt/$2.log 2>&1 < /dev/null &
