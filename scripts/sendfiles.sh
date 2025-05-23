#!/bin/bash

function log() {
    if [ -z "${1}" ]; then return; fi
    log_dir=${LOGFILE%/*}
    if [ ${log_dir} == ${LOGFILE} ]; then log_dir=""; fi
    if [[ ! -z ${log_dir} &&  ! -d ${log_dir} ]]; then
        mkdir -p ${log_dir};
    fi
    echo "$(date '+%m/%d %r') : $@" >> ${LOGFILE}
}

LOGFILE=/data/log/sendfiles-$(date +'%Y%m%d').log

# Location of LDM bin folder where pqinsert is
LDMBIN=/home/ldm/bin

log $@

folder=${1%/*}

for file in $@; do
    cmd="${LDMBIN}/pqinsert ${file}"
    eval ${cmd}
    #log ${cmd}
done

# Make a copy to the NAS
if grep -qs '/mnt/nas' /proc/mounts; then
    if [ ! -d /mnt/nas/${folder} ]; then
        mkdir -p /mnt/nas/${folder}
    fi
    cmd="cp -p $@ /mnt/nas/${folder}/"
    eval ${cmd}
    #log ${cmd}
fi

