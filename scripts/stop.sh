#!/bin/bash
proc=trxd
pid=$(pgrep ${proc})
if [ -z "${pid}" ]; then
	echo "Uanble to find the process"
	exit 0;
else
	kill -SIGINT ${pid}
	sleep 1
	k=0
	while [ ! -z $(pgrep ${proc}) ]; do
		echo "Waiting for process to end ..."
		sleep 1
		k=$((k+1))
		if [ ${k} -ge 3 ]; then
			kill -SIGINT ${pid}
		fi
	done
fi

