#!/bin/bash

. /root/blib-sh/blib.sh

LOGFILE=/data/log/warniflow-$(date +%Y%m%d).log

warn_if_low /data 48*1024*1024*1024

