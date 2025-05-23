#!/bin/bash

function log() {
    if [ -z "$1" ]; then return; fi
    if [ -z "$LOGFILE" ]; then
        LOGFILE="$HOME/boonlib.log"
        log $1
        log "LOGFILE undefined. Using LOGFILE=$LOGFILE"
        return
    fi
    log_dir=${LOGFILE%/*}
    if [ "$log_dir" == "$LOGFILE" ]; then log_dir=""; fi
    if [[ ! -z "$log_dir" &&  ! -d "$log_dir" ]]; then
        mkdir -p $log_dir;
    fi
    if [[ ! -z "$DEBUG" && "$DEBUG" == "1" ]]; then
        echo "`date '+%m/%d %r'` : $@"
    fi
    echo "$(date '+%Y/%m/%d %H:%M:%S') : $@" >> $LOGFILE
}

LOGFILE=messages.log

export PATH=.:/bin:/root/bin:/root/ReadyFlow/WinDriver1180_64/redist:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin

# Go to the folder where the program is located
cd /root/trx

fresh=$(cat /proc/uptime | awk {'print $1 < 30'})
if [ ${fresh} == 1 ]; then
    echo "========================= Rebooted =========================" >> ${LOGFILE}
fi

# Check to make sure WinDriver is loaded, expect dmesg to report 3 lines: 'loaded', 'unloaded', then another 'loaded'
#count=$(dmesg | grep "windrvr.*loaded" | wc -l)
#while [[ ${fresh} == 1 && ${count} -lt 3 ]]; do
#    fresh=$(cat /proc/uptime | awk {'print $1 < 30'})
#    count=$(dmesg | grep "windrvr.*loaded" | wc -l)
#    echo "fresh = ${fresh}   count = ${count}"
#    sleep 1
#done

# Check to make sure message.log reached certain messages
#k=0
#count=0
#while [[ ${fresh} == 1  && ${count} == 0 ]]; do
#    fresh=$(cat /proc/uptime | awk {'print $1 < 30'})
#    count=$(tail -n 80 /var/log/messages | grep "Startup finished" | wc -l)
#    sleep 1
#    k=$((k+1))
#    if [  $(expr ${k} % 10) == 0 ]; then
#        log "Waited ${k} seconds for system startup to finish ..."
#    fi
#done

# Check if the string 'RadarKit' appears in dmesg (check rc.local for echo 'RadarKit' > /dev/kmsg)
while [ -z "$(dmesg | grep RadarKit)" ]; do
    sleep 1
done

# Pentek related environment variables
export XILINXD_LICENSE_FILE=@arrc.ou.edu
export READYFLOW_71620_LINUX=/root/ReadyFlow/71620/linux/4.2
export WD_BASEDIR=/root/ReadyFlow/WinDriver1180_64
export LD_LIBRARY_PATH=${READYFLOW_71620_LINUX}/x86_64/lib:${WD_BASEDIR}/lib:${WD_BASEDIR}/kplugin:/usr/local/lib
export TERM=xterm-256color

# Exit early if there is already one running
if [ ! -z $(pgrep trxd) ]; then
    echo "There is already an instance running with pid $(pgrep trxd)"
    exit 0
fi

echo "Starting trxd ..."

trxd &
