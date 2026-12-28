#!/bin/sh
# smallpass.sh <icd json in the chroot>: vkarea cases with a firmware trace of each, traces in /tmp/q.tgz
D=/sys/kernel/debug/dri/0/pvr_fw; J=${1:-/usr/share/vulkan/icd.d/x}; rm -f /tmp/q_*; n=0
while read -r a; do [ -n "$a" ] || continue; n=$((n+1)); t=$(printf %02d $n)_$(echo $a | tr ' =' '_-'); printf 0x00000086 > $D/trace_mask
chroot /mnt/os/root /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_ICD_FILENAMES=$J /opt/vkarea $a 2>/dev/null | tail -1; cat $D/trace_0 > /tmp/q_$t.txt; printf 0x0 > $D/trace_mask; done <<X
w=480 h=272
w=449 h=137
w=256 h=96
w=449 h=137 cl=0
w=449 h=137 ds=32
w=449 h=137 ds=32 sl=1 ss=1
w=449 h=137 ds=32 dl=1 st=1 sl=1 ss=1
w=480 h=272 ds=32 dl=1 st=1 sl=1 ss=1
w=480 h=272 ds=24 dl=1 st=1 sl=1 ss=1
w=480 h=272 ds=32 dl=1 sl=1
w=480 h=272 ds=32 st=1 ss=1
w=449 h=137 draws=8
X
cd /tmp; tar -czf /tmp/q.tgz q_*
