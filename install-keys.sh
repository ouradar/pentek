#!/bin/bash

if [[ $(id -u) -ne 0 ]]; then
	echo "Please run as root";
	exit 1;
fi

if [ ! -d ${HOME}/.ssh ]; then
	mkdir ${HOME}/.ssh
	chmod 700 ${HOME}/.ssh
fi

if [ -f ${HOME}/.ssh/px10k_id_rsa ]; then
	echo "Keys exist. Skipped writing ..."
else
	echo "Copying keys to ~/.ssh ..."
	cp -p px10k_id_rsa ${HOME}/.ssh
	cp -p px10k_id_rsa.pub ${HOME}/.ssh
fi

if [ $(grep "root@px10k" ${HOME}/.ssh/authorized_keys | wc -l) -eq 0 ]; then
	cat ${HOME}/.ssh/px10k_id_rsa.pub >> ${HOME}/.ssh/authorized_keys
else
	echo "Keys exist. Skipped inserting key to authorized_keys"
fi

echo "Setting permissions of keys ..."
chmod 600 ${HOME}/.ssh/px10k_id_rsa
chmod 644 ${HOME}/.ssh/px10k_id_rsa.pub

if [ -f ${HOME}/.ssh/id_rsa ]; then
	echo "Keys exist."
	if [ ! -L ${HOME}/.ssh/id_rsa ]; then
		echo "Private key is not a symbolic link."
	fi
else
	ln -s px10k_id_rsa ${HOME}/.ssh/id_rsa
	ln -s px10k_id_rsa.pub ${HOME}/.ssh/id_rsa.pub
fi
