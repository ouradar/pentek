#!/bin/bash

. ${HOME}/Developer/boonleng/blib-sh/blib.sh

LOGFILE=/data/log/checknas-$(date +'%Y%m%d').log

if grep -qs 'nas' /proc/mounts; then
    slog "NAS okay."
else
    slog "Mounting NAS ..."
    mount /nas >/dev/null 2>&1
fi

