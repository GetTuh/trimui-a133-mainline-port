#!/bin/sh
# tsp-autostart.sh: starts EmulationStation at boot (inittab: "::once:/etc/tsp-autostart.sh"). SSH doesn't depend on it.
# To boot without it: put an empty file named "noknulli" on the card's boot partition (FAT, readable on any PC).
exec >/tmp/autostart.log 2>&1 </dev/null
B=$(findfs LABEL=TRIMUIBOOT) && mkdir -p /tmp/bootpart && mount -o ro "$B" /tmp/bootpart
[ -e /tmp/bootpart/noknulli ] && skip=1 || skip=0
umount /tmp/bootpart
[ $skip = 1 ] && { echo "noknulli found, not starting"; exit 0; }
# Compressed swap in memory (1 GB is little for some ports). Tried first and without readahead, as it is much faster than the card.
Z=/sys/block/zram0
if [ -e $Z ] && ! grep -q zram0 /proc/swaps; then
	echo lz4 > $Z/comp_algorithm; echo 512M > $Z/disksize
	mkswap /dev/zram0 > /dev/null && swapon -p 100 /dev/zram0 && { echo 100 > /proc/sys/vm/swappiness; echo 0 > /proc/sys/vm/page-cluster; }
fi
rm -f /tmp/es-hold	# /tmp is on the card, and tsp-stop.sh leaves this file
R=/mnt/os/root; quick=0; opt=
volume() {	# Like Knulli's S31emulationstation: the saved volume, once the menu is ready
	i=0; while [ ! -e $R/tmp/emulationstation.ready ] && [ $i -lt 60 ]; do sleep 1; i=$((i + 1)); done
	sh /root/tsp-knulli.sh sh /bin/bash -c '. /etc/profile.d/xdg.sh; v=$(knulli-settings-get-master audio.volume)
		case "$v" in ""|*[!0-9]*) v=80 ;; esac; knulli-audio setSystemVolume $v; trimui-volume-attenuate auto; echo "volume $v: $?"'
}
save() { sh /root/tsp-knulli.sh sh /bin/bash -c ". /etc/profile.d/xdg.sh; /etc/init.d/S27brightness stop; /etc/init.d/S27audioconfig stop"; }
network() {	# Wi-Fi as set in the menu, and name servers for the menu's system
	i=0; while [ ! -e $R/tmp/emulationstation.ready ] && [ $i -lt 60 ]; do sleep 1; i=$((i + 1)); done
	sh /etc/tsp-wifi.sh boot; [ ! -s /etc/resolv.conf ] || cp /etc/resolv.conf $R/tmp/resolv.conf
}
preload() {	# What the first game start needs, read ahead while the user looks at the menu
	i=0; while [ ! -e $R/tmp/emulationstation.ready ] && [ $i -lt 60 ]; do sleep 1; i=$((i + 1)); done
	[ -x $R/usr/bin/tsp-preload ] || return	# the system is mounted only now
	sleep 2; nice -n 19 chroot $R /usr/bin/tsp-preload > /dev/null 2>&1; echo "preload: $?, $(cut -d' ' -f1 /proc/uptime) s after power-on"
	[ ! -x $R/usr/bin/tsp-portmaster ] || nice -n 19 chroot $R /usr/bin/env -i PATH=/usr/bin:/usr/sbin:/bin:/sbin /usr/bin/tsp-portmaster
}
first_song() {	# The anthem (or a song in /userdata/system/first-song) is the first after power-on: until it plays, the menu finds no other
	D=$R/usr/share/knulli/music; sh /root/tsp-knulli.sh start > /dev/null; F=$R/userdata/system/first-song
	[ -n "$(ls $F 2>/dev/null)" ] || F=$R/usr/share/knulli/first-song
	[ -n "$(ls $F 2>/dev/null)" ] && [ -d $D ] && mount --bind $F $D || return 0
	( i=0; while [ $i -lt 120 ]; do
		p=$(pidof emulationstation) && ls -l $(printf '/proc/%s/fd ' $p) 2>/dev/null | grep -q "/music/\|/first-song/" && break
		sleep 0.5; i=$((i + 1))
	done; umount -l $D; echo "first song: $i, $(cut -d' ' -f1 /proc/uptime) s after power-on" ) &
}
first_song
network &
preload &
sh /etc/tsp-battery.sh > /tmp/battery.log 2>&1 &
while [ $quick -lt 3 ]; do
	while [ -e /tmp/es-hold ]; do sleep 2; done	# for tests: another program has the screen
	t0=$(cut -d. -f1 /proc/uptime)
	rm -f $R/tmp/emulationstation.ready
	volume &
	sh /root/knulli-es.sh emulationstation --exit-on-reboot-required $opt > /tmp/es.log 2>&1
	opt=--no-startup-game
	# EmulationStation leaves these files if the user chose to restart or turn off
	[ -e $R/tmp/shutdown.please ] && { save; sync; poweroff; exit 0; }
	[ -e $R/tmp/restart.please ] && { save; sync; reboot; exit 0; }
	# Not forever, if it crashes right away
	[ $(($(cut -d. -f1 /proc/uptime) - t0)) -lt 20 ] && quick=$((quick + 1)) || quick=0
	sleep 1
done
if [ -e /mnt/os/system ]; then	# back to the ready-made system
	echo "$(cat /mnt/os/system) failed, back to knulli"; cp /tmp/es.log /mnt/os/es-failed.log
	mv /mnt/os/system /mnt/os/system.failed; sync; reboot; exit 0
fi
echo "EmulationStation stopped 3 times in a row, giving up"
