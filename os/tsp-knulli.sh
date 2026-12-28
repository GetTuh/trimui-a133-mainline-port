#!/bin/sh
# tsp-knulli.sh start|stop|sh [cmd]: Knulli's system with our layer, in a chroot of the running system.
# None of Knulli's init scripts run, so it cannot touch partitions. Needs /mnt/os (LABEL=TSPOS).
set -eu
O=/mnt/os; R=$O/root
mnt() { mountpoint -q "$2" || mount $3 "$1" "$2"; }
case "$1" in
start)
	mkdir -p $O $O/base $R $O/upper $O/work $O/userdata
	mountpoint -q $O || mount -t ext4 "$(findfs LABEL=TSPOS)" $O
	mkdir -p $O/base $R $O/upper $O/work $O/userdata
	mnt $O/boot/knulli $O/base "-t squashfs -o ro,loop"
	mountpoint -q $R || mount -t overlay overlay -o lowerdir=$O/layer:$O/base,upperdir=$O/upper,workdir=$O/work $R
	mnt /proc $R/proc --bind; mnt /sys $R/sys --bind; mnt /dev $R/dev --bind; mnt /dev/pts $R/dev/pts --bind
	mkdir -p /dev/shm; mountpoint -q /dev/shm || mount -t tmpfs -o mode=1777 tmpfs /dev/shm
	for d in tmp run var media; do mnt tmpfs $R/$d "-t tmpfs -o mode=1777"; done
	mkdir -p $R/var/run $R/var/log $R/userdata $R/boot/boot
	mnt $O/userdata $R/userdata --bind
	[ -e $O/userdata/system ] || cp -a $R/usr/share/knulli/datainit/. $O/userdata/
	echo "ready: $R" ;;
stop)
	for p in /proc/[0-9]*; do [ "$(readlink $p/root)" = $R ] && kill "${p#/proc/}"; done; sleep 1
	for d in userdata media var run tmp dev/pts dev sys proc; do umount $R/$d || true; done
	umount $R; umount $O/base ;;
sh)
	shift; [ $# -gt 0 ] || set -- /bin/bash
	exec chroot $R /usr/bin/env -i HOME=/userdata/system PATH=/usr/bin:/usr/sbin:/bin:/sbin TERM=linux LANG=en_US.UTF-8 "$@" ;;
esac
