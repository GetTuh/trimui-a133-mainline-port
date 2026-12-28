#!/bin/sh
# gpudrv.sh dev|orig: switch between the patched kernel module and the built-in GPU driver
D=1800000.gpu; P=/sys/bus/platform/drivers
case $1 in
dev) [ -e $P/powervr/$D ] && echo $D > $P/powervr/unbind; sleep 1
  grep -q powervr_dev /proc/modules || insmod ${2:-/tmp/powervr_dev.ko} exp_hw_support=1 || { echo $D > $P/powervr/bind; exit 1; } ;;
orig) grep -q powervr_dev /proc/modules && rmmod powervr_dev; sleep 1; echo $D > $P/powervr/bind ;;
esac; sleep 1; readlink /sys/bus/platform/devices/$D/driver; ls /dev/dri
