#!/bin/sh
# knulli-es.sh <program...>: cage from the Alpine chroot, the program from Knulli (first test)
R=/mnt/os/root
mkdir -p $R/run/xdg /tmp/edge/tmp/xdg
mountpoint -q $R/run/xdg || mount --bind /tmp/edge/tmp/xdg $R/run/xdg
pidof cage >/dev/null || { rm -f /tmp/edge/tmp/xdg/wayland-*; setsid sh /root/wayland-session.sh sleep 100000 > /tmp/cage.log 2>&1 < /dev/null & sleep 6; }
W=$(ls /tmp/edge/tmp/xdg | grep -m1 "^wayland-[0-9]$")
exec chroot $R /usr/bin/env -i HOME=/userdata/system PATH=/usr/bin:/usr/sbin:/bin:/sbin LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 XDG_RUNTIME_DIR=/run/xdg WAYLAND_DISPLAY=$W SDL_VIDEODRIVER=wayland SDL_NOMOUSE=1 MESA_LOADER_DRIVER_OVERRIDE=zink PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 "$@"
