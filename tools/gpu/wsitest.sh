#!/bin/sh
# wsitest.sh <driver json name> [triangles]: vkwsi with and without rotated swapchain images, compares the results
D=$1; T=${2:-0}; R=/mnt/os/root
for r in 0 1; do mkdir -p $R/userdata/wsi$r; rm -f $R/userdata/wsi$r/*.raw
chroot $R /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_DRIVER_FILES=/opt/$D.json XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-1 \
	PVR_ROTATE_SWAPCHAIN=$r timeout 60 /opt/vkwsi /userdata/wsi$r 0 $T > /tmp/wsi$r.txt 2>&1; echo "rotate=$r rc $?"; done
paste /tmp/wsi0.txt /tmp/wsi1.txt | awk '{print $1, $2, $4, ($2==$4 ? "same" : "DIFFERENT")}'
dmesg | grep -iE "powervr|gpu" | grep -vE "Unsupported|Initialized|loaded firm" | tail -3
