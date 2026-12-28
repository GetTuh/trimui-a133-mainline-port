#!/bin/sh
# tsp-autostart.sh: starts EmulationStation at boot (inittab: "::once:/etc/tsp-autostart.sh"). SSH doesn't depend on it.
# To boot without it: put an empty file named "noknulli" on the card's boot partition (FAT, readable on any PC).
exec >/tmp/autostart.log 2>&1 </dev/null
B=$(findfs LABEL=TRIMUIBOOT) && mkdir -p /tmp/bootpart && mount -o ro "$B" /tmp/bootpart
[ -e /tmp/bootpart/noknulli ] && skip=1 || skip=0
umount /tmp/bootpart
[ $skip = 1 ] && { echo "noknulli found, not starting"; exit 0; }
R=/mnt/os/root; quick=0; opt=
volume() {	# Like Knulli's S31emulationstation: the saved volume, once the menu is ready
	i=0; while [ ! -e $R/tmp/emulationstation.ready ] && [ $i -lt 60 ]; do sleep 1; i=$((i + 1)); done
	sh /root/tsp-knulli.sh sh /bin/bash -c '. /etc/profile.d/xdg.sh; v=$(knulli-settings-get-master audio.volume)
		case "$v" in ""|*[!0-9]*) v=80 ;; esac; knulli-audio setSystemVolume $v; trimui-volume-attenuate auto; echo "volume $v: $?"'
}
save() { sh /root/tsp-knulli.sh sh /bin/bash -c ". /etc/profile.d/xdg.sh; /etc/init.d/S27brightness stop; /etc/init.d/S27audioconfig stop"; }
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
