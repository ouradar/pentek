#!/bin/bash

# Find the log file
if [ $(uname) == "Darwin" ]; then
    LOG=$(find data/log -name '*.log' -exec stat -f '%i %N' {} \; | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    if [ -z ${LOG} ]; then
        LOG=$(find /data/log -name '*.log' -exec stat -f '%i %N' {} \; | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    fi
    if [ -z ${LOG} ]; then
        LOG=$(find ~/Developer/radarkit/data/log -name '*.log' -exec stat -f '%i %N' {} \; | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    fi
else
    LOG=$(find data/log -name '*.log' -printf "%T@ %p\n" | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    if [ -z ${LOG} ]; then
        LOG=$(find /data/log -name '*.log' -printf "%T@ %p\n" | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    fi
    if [ -z ${LOG} ]; then
        LOG=$(find ~/Developer/radarkit/data/log -name '*.log' -printf "%T@ %p\n" | grep -e "\(trxd\|rkutil\)" | sort -n | awk '{print $2}' | tail -n 1)
    fi
fi

clear

# Check the number of lines
lines=$(tput lines)
lines=$((lines - 11))

if [ -f "${HOME}/blib-sh/blib.sh" ]; then
    . ${HOME}/blib-sh/blib.sh
    check_process rkutil trxd tweeta tweeto tweety pedzy main.py | textout "Processes" "\033[38;5;118"
    fecho

    echo "" | textout "Log = ${LOG} (last ${lines} lines)" "\033[38;5;118"
    tput sgr0
else
    echo "Log = ${LOG} (last ${lines} lines)"
    echo "==="
fi

if [ ! -z ${LOG} ]; then
    tail -n ${lines} ${LOG}
else
    echo "No logs"
fi


