#!/bin/sh
# shotfb.sh: is what the display reads the same as what sway draws? Dumps both with dumpfb while vkwsi runs (fbA: direct, fbB: during a screenshot)
R=/mnt/os/root; mountpoint -q /tmp/edge/mnt/k || mount --bind $R/var/run /tmp/edge/mnt/k
chroot $R /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_DRIVER_FILES=/opt/ro.json XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-1 PVR_ROTATE_SWAPCHAIN=1 WAYLAND_DEBUG=client timeout 60 /opt/vkwsi /tmp 8 >/tmp/o1 2>&1 &
sleep 5; st() { sed -n /plane-2/,/crtc-pos/p /sys/kernel/debug/dri/1/state | grep imported; }
chroot $R /opt/dumpfb /dev/dri/card1 /tmp/fbA.raw; st
(for i in 1 2 3 4 5 6; do chroot /tmp/edge /usr/bin/env XDG_RUNTIME_DIR=/mnt/k WAYLAND_DISPLAY=wayland-1 grim -t ppm /tmp/shot.ppm; done) & 
for i in $(seq 30); do if st | grep -q no; then chroot $R /opt/dumpfb /dev/dri/card1 /tmp/fbB.raw; st; break; fi; done; wait
grep -E "geometry|mode\(|transform" /tmp/o1 | head
