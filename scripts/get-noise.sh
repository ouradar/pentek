#!/bin/bash

noise=$(/root/px10k/scripts/measure-noise.sh | grep ADU)
noise=${noise##*be }
#noise=${noise% ADU^2}

echo "$(date +'%Y/%m/%d %H:%M:%S') : Noise = ${noise}" >> /root/noise.log

