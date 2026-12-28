#!/bin/sh
# tsp-stop.sh: leaves the card's file systems clean at restart and power off (inittab: "::shutdown:/etc/tsp-stop.sh").
# init runs this before it ends the other programs, so "umount -a" alone finds everything busy. Takes 1-6 s.
O=/mnt/os; R=$O/root
inside() { for p in /proc/[0-9]*; do case "$(readlink $p/root)" in $R|$R/*) echo ${p#/proc/} ;; esac; done; }
touch /tmp/es-hold	# tsp-autostart.sh: don't start the menu again
p=$(inside); [ -z "$p" ] || kill $p 2>/dev/null
i=0; while [ -n "$(inside)" ] && [ $i -lt 20 ]; do sleep 0.2; i=$((i + 1)); done
p=$(inside); [ -z "$p" ] || { kill -9 $p 2>/dev/null; sleep 0.3; }
swapoff -a 2>/dev/null
sync
# Newest mounts first: everything below /mnt, then what is left
awk '$2 ~ "^/(mnt|media)/" || $2 ~ "^/tmp/" {print $2}' /proc/mounts | sed '1!G;h;$!d' | while read -r m; do umount "$m" 2>/dev/null; done
left=$(awk '$2 ~ "^/mnt/" && $1 ~ "^/dev/mmc" {print $2}' /proc/mounts)
[ -z "$left" ] || { echo "$(date): still busy: $left"; ps; } > /last-stop.log
sync
mount -o remount,ro / 2>/dev/null
# Whatever is still in use gets read-only by force, which also leaves it clean
echo 1 > /proc/sys/kernel/sysrq 2>/dev/null; echo u > /proc/sysrq-trigger 2>/dev/null
sleep 0.5
