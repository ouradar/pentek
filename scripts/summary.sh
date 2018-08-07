#!/bin/bash

clear

if [ -f "${HOME}/blib-sh/blib.sh" ]; then
    . ${HOME}/blib-sh/blib.sh
    check_process rktest trxd tweeta tweeto tweety pedzy | textout "Processes" "\033[38;5;118"
    fecho
fi

LOG=$(find /data/log/*.log -printf "%T@ %p\n" | grep -e "\(trxd\|rktest\)" | sort -n | awk '{print $2}' | tail -n 1)

echo "" | textout "Log = ${LOG}" "\033[38;5;118"
tput sgr0
if [ ! -z ${LOG} ]; then
    tail -n 40 $LOG
else
    echo "No logs"
fi
