#!/bin/bash

target_directory="/root/trx";

if [ ! -d ${target_directory} ]; then
    mkdir -p /root/trx
fi
version=$(trxd --version)
if [[ -f "${target_directory}/trxd" || -L "${target_directory}/trxd" ]]; then
    rm ${target_directory}/trxd
fi
cmd="cp -p trxd ${target_directory}/trxd-${version}"
echo $cmd
eval $cmd

cp -p scripts/warn-if-low.sh ${target_directory}/scripts
cp -p scripts/summary.sh ${target_directory}/scripts
cp -p scripts/start.sh ${target_directory}/scripts
cp -p scripts/stop.sh ${target_directory}/scripts

cd ${target_directory}
ln -s trxd-${version} trxd
cd -

bin_directory="/root/bin";
if [ ! -d ${bin_directory} ]; then
    mkdir -p ${bin_directory} 
fi
cd ${bin_directory}
if [ ! -L start.sh ]; then
    ln -s ${target_directory}/scripts/start.sh .
    ln -s ${target_directory}/scripts/stop.sh .
    ln -s ${target_directory}/scripts/summary.sh .
    ln -s summary.sh s
fi
cd -
