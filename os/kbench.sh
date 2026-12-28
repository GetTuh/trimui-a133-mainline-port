#!/bin/sh
# Needs perf and a chroot at /mnt/data/edge (see docs/os-knulli.md). Stops the menu while it runs.
# kb2.sh <tag>: kernel speed at a fixed clock (1608 MHz), 5 rounds pinned to one core: best and median. Needs perf in the edge chroot.
E=/mnt/data/edge; [ -e $E/proc/1 ] || mount -t proc p $E/proc; P=/sys/devices/system/cpu/cpufreq/policy0
touch /tmp/es-hold; for p in $(pidof emulationstation); do kill $p; done; sleep 4; echo 1608000 > $P/scaling_max_freq; echo performance > $P/scaling_governor
mkdir -p /sys/fs/cgroup; PIN=; which taskset >/dev/null && PIN="taskset 4"; [ -n "$PIN" ] || { [ -e /mnt/os/root/usr/bin/taskset ] && cp /mnt/os/root/usr/bin/taskset $E/tmp/ && PIN=""; }
r() {
	n=$1; shift; i=0
	while [ $i -lt 5 ]; do $PIN chroot $E "$@" 2>&1 | awk '/usecs\/op/{print $1}'; i=$((i+1)); done | sort -n > /tmp/kb.txt
	awk -v n="$n" '{a[NR]=$1} END{printf "%s: best %.3f median %.3f us\n", n, a[1], a[int((NR+1)/2)]}' /tmp/kb.txt
}
echo "$1 (pinned: ${PIN:-no})"; r pipe perf bench sched pipe -l 100000; r syscall perf bench syscall basic -l 3000000; r fork perf bench syscall fork -l 1000
echo 2000000 > $P/scaling_max_freq; echo schedutil > $P/scaling_governor; rm -f /tmp/es-hold
