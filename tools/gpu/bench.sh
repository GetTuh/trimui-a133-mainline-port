#!/bin/sh
# bench.sh: pass times, then vkmark's default list. /tmp/bench.log
T=/sys/class/thermal/thermal_zone0/temp; touch /tmp/es-hold; for p in $(pidof emulationstation); do kill $p; done
{ echo "start $(cat $T) $(md5sum /mnt/data/edge/usr/lib/libvulkan_powervr_mesa.so | cut -c1-8) $(uname -v)"
for a in "shader=flat" "shader=tex" "shader=tex blend=1 under=1"; do echo "$a: $(chroot /tmp/edge /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 /root/t/vkpass $a reps=300 2>/dev/null | tail -1)"; done
sh /root/fpsreal.sh; echo "end $(cat $T)"; dmesg | grep -iE "powervr|gpu" | grep -vE "Unsupported|Initialized|loaded firm" | tail -3; echo BENCH DONE; } > /tmp/bench.log 2>&1
