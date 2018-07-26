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

# Use the first file as template for the archive filename
afile="${1%%-[ZVWDPR].nc}.tgz"
folder=${1%/*}
cd ${folder}

# Archive filename without the path
afile=${afile##*/}
files=""
for file in $@; do
    files="${files} ${file##*/}"
done

# The command to compress the files into a tgz archive
cmd="tar -czf $afile $files"
#slog ${cmd}
eval ${cmd}
# Remove the original .nc files
# rm -f ${files}

# Go back to the previous folder
cd - > /dev/null
log ${afile}
