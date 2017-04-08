#!/bin/bash

. ${HOME}/boonlib-sh/boonlib.sh

#LOGFILE=${HOME}/handlefiles.log
LOGFILE=/data/log/handlefiles-$(date +'%Y%m%d').log

# Location of LDM bin folder where pqinsert is
LDMBIN=/home/ldm/bin

# slog $@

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
#rm -f ${files}

# Go back to the previous folder
cd - > /dev/null
slog ${afile}

cmd="${LDMBIN}/pqinsert ${folder}/${afile}"
eval ${cmd}
# slog ${cmd}

# Make a copy to the NAS
if grep -qs 'raxpol-nas' /proc/mounts; then
    if [ ! -d /nas/${folder} ]; then
        mkdir -p /nas/${folder}
    fi
    cmd="cp -p ${folder}/${afile} /nas/${folder}/${afile}"
    eval ${cmd}
    $slog ${cmd}
fi

