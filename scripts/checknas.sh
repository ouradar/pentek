#!/bin/bash

. /${HOME}/boonlib-sh/boonlib.sh

LOGFILE=/data/log/checknas-$(date +'%Y%m%d').log

if grep -qs 'raxpol-nas' /proc/mounts; then
    slog "NAS okay."
else
    slog "Mounting NAS ..."
    mount raxpol-nas:/Data /nas >/dev/null 2>&1
fi

