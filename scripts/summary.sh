#!/bin/bash

. /root/boonlib-sh/boonlib.sh

clear
check_process trxd | textout "Processes" green

fecho

echo "" | textout "Log" green
tput sgr0

LOG="/root/trx/messages.log"
tail -n 40 $LOG

