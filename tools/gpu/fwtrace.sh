#!/bin/sh
# trace.sh <driver> <scene>...: firmware traces as tar on stdout
mountpoint -q /sys/kernel/debug || mount -t debugfs none /sys/kernel/debug
D=$(ls -d /sys/kernel/debug/dri/*/pvr_fw | head -1); cd /tmp; T=$1; shift; rm -f y_*.txt
for sc in "$@"; do n=$(echo $sc | tr ':=' '__'); printf 0x00000086 > $D/trace_mask
(chroot /tmp/edge /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_ICD_FILENAMES=/root/drv/$T.json timeout 10 vkmark --winsys headless -s 1280x720 -b $sc:duration=1 >/dev/null 2>&1) & sleep 0.9; cat $D/trace_0 > /tmp/y_$n.txt; wait; printf 0x0 > $D/trace_mask; done
tar -czf - y_*.txt; rm y_*.txt
