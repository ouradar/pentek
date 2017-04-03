#!/bin/bash

. /root/boonlib-sh/boonlib.sh

clear
check_process rktest trxd | textout "Processes" green

fecho

echo "" | textout "Log" green
tput sgr0
LOG=$(ls /data/logs/trxd/*.log | tail -n 1)
tail -n 40 $LOG

