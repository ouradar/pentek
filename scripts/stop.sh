#!/bin/bash
proc=trxd
pid=$(pgrep ${proc})
if [ -z ${pid} ]; then
	echo "Uanble to find the process"
	exit 0;
else
	kill -SIGINT ${pid}
	
	while [ ! -z $(pgrep ${proc}) ]; do
		sleep 1
		echo "Waiting for process to end ..."
	done
fi

