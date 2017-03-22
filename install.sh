#!/bin/bash

if [ ! -d "/root/trx" ]; then
    mkdir -p /root/trx
fi
version=$(trxd --version)
if [[ -f "/root/trx/trxd" || -L "/root/trx/trxd" ]]; then
    rm /root/trx/trxd
fi
cp -p trxd /root/trx/trxd-${version}
ln -s trxd-${version} /root/trx/trxd
