#!/bin/bash

if [ ! -d "/root/trx" ]; then
    mkdir -p /root/trx
fi
version=$(trxd --version)
if [[ -f "/root/trx/trxd" || -L "/root/trx/trxd" ]]; then
    rm /root/trx/trxd
fi
cmd="cp -p ../trxd /root/trx/trxd-${version}"
echo $cmd
eval $cmd
cd /root/trx
ln -s trxd-${version} trxd
cd -

