#!/bin/sh
# ktest.sh <tag>: compares kernels: scheduler and system call speed, then the menu when idle (interrupts, GPU jobs, battery voltage)
uname -v; E=/mnt/data/edge; [ -e $E/proc/1 ] || mount -t proc p $E/proc; [ -e $E/dev/null ] || mount --bind /dev $E/dev; T=/sys/kernel/tracing; [ -e $T/trace ] || mount -t tracefs t $T
touch /tmp/es-hold; for p in $(pidof emulationstation); do kill $p; done; sleep 4; echo performance > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor
for i in 1 2 3; do chroot $E perf bench sched pipe -l 100000 2>/dev/null | awk '/usecs\/op/{printf "pipe %s us  ", $1}'; chroot $E perf bench syscall basic -l 3000000 2>/dev/null | awk '/usecs\/op/{print "syscall", $1, "us"}'; done
chroot $E perf bench sched messaging -g 10 -l 200 2>/dev/null | grep Total
echo schedutil > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor; rm -f /tmp/es-hold /mnt/os/root/tmp/emulationstation.ready; i=0; while [ ! -e /mnt/os/root/tmp/emulationstation.ready ] && [ $i -lt 30 ]; do sleep 1; i=$((i+1)); done; sleep 14
i2c() { awk '/mv64xxx_i2c/{print $2}' /proc/interrupts; }; tr() { cat /sys/devices/system/cpu/cpufreq/policy0/stats/total_trans; }; a=$(i2c); c=$(tr)
echo > $T/trace; echo 1 > $T/events/gpu_scheduler/drm_sched_job_run/enable; s=0; i=0; while [ $i -lt 32 ]; do u=$(sed -n "s/^POWER_SUPPLY_VOLTAGE_NOW=//p" /sys/class/power_supply/axp20x-battery/uevent); s=$((s+u/100)); i=$((i+1)); sleep 0.3; done; echo 0 > $T/events/gpu_scheduler/drm_sched_job_run/enable
echo "$1 menu idle 10 s: i2c irq $(($(i2c)-a)), clock changes $(($(tr)-c)), gpu jobs $(grep -c drm_sched_job_run: $T/trace), $((s/32)) x0.1mV, mem $(free -m | awk '/Mem/{print $3 "+" $6 "/" $7}')"; timeout 4 cat /dev/input/event4 2>/dev/null | wc -c | awk '{print "stick events in 4 s:", $1/24}'
