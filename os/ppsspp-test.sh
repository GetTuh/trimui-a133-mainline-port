#!/bin/sh
# ppt.sh <binary> <backend "3 (VULKAN)"|"0 (OPENGL)"> <tag> [ENV=..]: PPSSPP in the user's saved scene; speed counter, CPU and GPU use.
# Its folders are fixed in the program, so it runs in a mount namespace with copies over them: nothing of the user's is changed.
[ "$ISO" = 1 ] || { ISO=1 exec unshare -m sh "$0" "$@"; }
mount --make-rprivate / 2>/dev/null
R=/mnt/os/root; B=$1; G=$2; T=$3; shift 3
W=/mnt/os/ppt; rm -rf /mnt/os/ppt; mkdir -p $W/c $W/s $W/k; U=$R/userdata
cp -a $U/system/configs/ppsspp/. $W/c/; cp -a $U/saves/psp/. $W/s/; rm -f $W/c/PSP/SYSTEM/FailedGraphicsBackends.txt
I=$W/c/PSP/SYSTEM/ppsspp.ini; sed -i "s/^GraphicsBackend.*/GraphicsBackend = $G/; s/^iShowStatusFlags.*/iShowStatusFlags = 6/; $EDIT" $I
mount --bind $W/c $U/system/configs/ppsspp && mount --bind $W/s $U/saves/psp && mount --bind $W/k $U/system/cache || exit 1
chroot $R /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 MESA_LOADER_DRIVER_OVERRIDE=zink XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland HOME=/userdata/system XDG_CONFIG_HOME=/userdata/system/configs XDG_DATA_HOME=/userdata/saves "$@" $B "/userdata/roms/psp/God of War - Ghost of Sparta (Europe, Australia).iso" --fullscreen "--state=/userdata/saves/psp/God of War - Ghost of Sparta (Europe, Australia)_0.ppst" > /tmp/pp-$T.log 2>&1 &
sleep 22; N=${B##*/}; P=$(pidof $N); [ -n "$P" ] || { echo "$T: not running"; tail -4 /tmp/pp-$T.log; exit 1; }
thr() { for t in /proc/$P/task/*; do echo "${t##*/} $(sed 's/.*(\(.*\)).*/\1/; s/ /_/g' $t/stat) $(sed 's/.*) //' $t/stat | cut -d' ' -f12,13)"; done; }
thr > /tmp/a0; for i in 1 2 3; do chroot $R /opt/dumpfb /dev/dri/card1 /tmp/pp$T$i.raw >/dev/null; sleep 3; done; thr > /tmp/a1
echo "== $T, MHz $(($(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)/1000)), temp $(cat /sys/class/thermal/thermal_zone0/temp)"
awk 'NR==FNR{a[$1]=$3+$4;next} {d=$3+$4-a[$1]; if (d>40) print d/9.2 "% " $2}' /tmp/a0 /tmp/a1 | sort -nr | head -5
for i in 1 2 3 4 5 6 7 8; do sed -n /plane-2/,/crtc-pos/p /sys/kernel/debug/dri/1/state | grep imported; sleep 0.13; done | sort | uniq -c
kill $P; sleep 2; pidof $N >/dev/null && kill -9 $P
