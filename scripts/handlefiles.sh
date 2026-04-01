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

LOGFILE=/data/log/handlefiles-$(date +'%Y%m%d').log

# Location of LDM bin folder where pqinsert is
LDMBIN=/home/ldm/bin

# log $@

# Use the first file as template for the archive filename
if [[ ${1} == *-Z.nc ]]; then
    afile="${1%%-Z.nc}.txz"
elif [[ ${1} == *.nc ]]; then
    afile="${1%%.nc}.txz"
else
    afile="${1}.txz"
fi
folder=${1%/*}
if [ ! -z ${folder} ]; then
    cd ${folder}
fi

# Archive filename without the path
afile=${afile##*/}
files=""
for file in $@; do
	files="${files} ${file##*/}"
done

# The command to compress the files into an archive file
cmd="tar -cJf $afile $files"
#slog ${cmd}
eval ${cmd}
# Remove the original .nc files
rm -f ${files}

# Go back to the previous folder
if [ ! -z ${folder} ]; then
    cd - > /dev/null
fi
log ${afile}

cmd="${LDMBIN}/pqinsert ${folder}/${afile}"
eval ${cmd}
log ${cmd}

# Make a copy to the NAS
if grep -qs '/mnt/nas' /proc/mounts; then
    dst_folder=${folder#/data/moment/}
    if [ ! -d /mnt/nas/${dst_folder} ]; then
        mkdir -p /mnt/nas/${dst_folder}
    fi
    cmd="cp -p ${folder}/${afile} /mnt/nas/${dst_folder}/${afile}"
    eval ${cmd}
    log ${cmd}
fi

