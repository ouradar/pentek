#!/bin/bash
proc=trxd
pid=$(pgrep ${proc})
if [ -z "${pid}" ]; then
	echo "Uanble to find the process"
	exit 0;
else
	kill -SIGUSR1 ${pid}
	sleep 0.2
	k=0
	while [ ! -z $(pgrep ${proc}) ]; do
        if [ $((k%5)) == 0 ]; then
    		echo "Waiting for process to end ..."
        fi
		sleep 0.2
		k=$((k+1))
		if [[ ${k} -ge 5 && ! -z $(pgrep ${proc}) ]]; then
			kill -SIGINT ${pid}
		fi
	done
fi

