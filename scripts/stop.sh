#!/bin/bash
proc=trxd
pid=$(pgrep ${proc})
if [ -z "${pid}" ]; then
	echo "Uanble to find the process"
	exit 0;
else
	kill -SIGINT ${pid}
	sleep 1
	while [ ! -z $(pgrep ${proc}) ]; do
		echo "Waiting for process to end ..."
		sleep 1
	done
fi

