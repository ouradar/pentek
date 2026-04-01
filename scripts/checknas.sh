#!/bin/bash

. /${HOME}/blib-sh/blib.sh

LOGFILE=/data/log/checknas-$(date +'%Y%m%d').log

if grep -qs 'raxpol-nas' /proc/mounts; then
    slog "NAS okay."
else
    slog "Mounting NAS ..."
    # mount raxpol-nas:/Data /mnt/nas >/dev/null 2>&1
    mount -o nolock nas:/Data/data/moment /mnt/nas
fi

