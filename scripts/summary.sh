#!/bin/bash

. /root/boonlib-sh/boonlib.sh

clear
check_process rktest trxd tweeta tweeto pedzy | textout "Processes" green

fecho

LOG="messages"
if [ ! -f ${LOG} ]; then
    if [ -d data/log ]; then
        LOG=$(find data/log -name 'trxd*.log' | sort | tail -n 1)
    else
        LOG=""
    fi
fi
if [ -z ${LOG} ]; then
    if [ -d data/log ]; then
        LOG=$(find data/log -name 'rk*.log' | sort | tail -n 1)
    fi
fi
if [ -z ${LOG} ]; then
    if [ -d /data/log ]; then
        LOG=$(find /data/log -name 'trxd*.log' | sort | tail -n 1)
    fi
fi
echo "" | textout "Log = ${LOG}" green
tput sgr0
if [ ! -z ${LOG} ]; then
    tail -n 40 $LOG
else
    echo "No logs"
fi

