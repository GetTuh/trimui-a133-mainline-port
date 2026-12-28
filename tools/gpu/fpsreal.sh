#!/bin/sh
# fpsreal.sh [seconds] [scene...]: vkmark with the installed driver, counted fps and really drawn fps (see backlog.c)
D=${1:-10}; [ $# -gt 0 ] && shift; B=; for s in "$@"; do B="$B -b $s:duration=$D"; done
chroot /tmp/edge /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 LD_PRELOAD=/root/t/fs/backlog-musl.so vkmark --winsys headless -s 1280x720 $B 2>&1 | grep -E "FPS|Score|rror"
