#!/bin/bash

# Check to make sure WinDriver is loaded, expect dmesg to have 3 lines: loaded, unloaded, loaded again
count=$(dmesg | grep "WinDriver" | wc -l)
while [ ${count} -lt 3 ]; do
	count=$(dmesg | grep "WinDriver" | wc -l)
	sleep 1
done

#count=$(dmesg | grep "pci .* for MSI/MSI-X" | wc -l)
#while [ ${count} -lt 2 ]; do
#    count=$(dmesg | grep "pci .* for MSI/MSI-X" | wc -l)
#    sleep 1
#done

## Check to make sure "Reached target Login Prompts" happens after that.
upmin=$(uptime --pretty | awk {'print $2'})
if [ ${upmin} -lt 1 ]; then
    sleep 3
    count=0
    while [ ${count} -lt 1 ]; do
        count=$(tail -n 80 /var/log/messages | grep "Reached target Login Prompts" | wc -l)
        #echo "count = ${count}"
        sleep 1
    done
fi

# Pentek related environment variables
export XILINXD_LICENSE_FILE=@arrc.ou.edu
export READYFLOW_71620_LINUX=/root/ReadyFlow/71620/linux/4.2
export WD_BASEDIR=/root/ReadyFlow/WinDriver1180_64
export LD_LIBRARY_PATH=${READYFLOW_71620_LINUX}/x86_64/lib:${WD_BASEDIR}/lib:${WD_BASEDIR}/kplugin:/usr/local/lib

# Go to the folder where the program is located
cd /root/trx
echo "========================= Rebooted =========================" >> messages.log
./trxd &

