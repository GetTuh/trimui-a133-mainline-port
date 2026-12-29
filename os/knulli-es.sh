#!/bin/sh
# knulli-es.sh [program...]: Knulli's EmulationStation (or another program) with sound, from the running system.
# Only the services it needs are started, not Knulli's init scripts.
R=/mnt/os/root
sh /root/tsp-knulli.sh start || exit 1
ip link set lo up
# Programs and libraries of the compositor and the menu, read ahead on two other cores while the services start
L=/usr/share/knulli/tsp-readahead.list; for n in 0 1; do [ ! -e $R$L ] || nice chroot $R /bin/sh -c "awk 'NR%2==$n' $L | xargs cat" > /dev/null 2>&1 < /dev/null & done
echo trimui-smart-pro > $R/boot/boot/knulli.board
[ $# -gt 0 ] || set -- emulationstation --no-splash
exec chroot $R /usr/bin/env -i HOME=/userdata/system PATH=/usr/bin:/usr/sbin:/bin:/sbin LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 \
	/bin/bash -c '
. /etc/profile.d/xdg.sh; . /etc/profile.d/dbus.sh
pidof dbus-daemon >/dev/null || { mkdir -p /var/run/dbus /var/lib/dbus; dbus-uuidgen --ensure; /etc/init.d/S01dbus start; }
pidof udevd >/dev/null || { /sbin/udevd -d; udevadm trigger --action=add --subsystem-match=input --subsystem-match=sound; udevadm settle --timeout=10; }
# The rest runs while the screen is set up; tsp-session-app waits for it before it starts the menu
rm -f /var/run/tsp-services; (
pidof pipewire >/dev/null || /etc/init.d/S06audio start
[ -e /userdata/system/data.version ] || sh /etc/init.d/S12populateshare start  # only creates folders and copies defaults
[ -e /boot/boot/knulli.board.capability ] || bash /etc/init.d/S02generate-capability start 2>/dev/null
pidof thd >/dev/null || { /etc/init.d/S50triggerhappy start; /etc/init.d/S27brightness start; }  # volume, brightness, power button
touch /var/run/tsp-services ) < /dev/null &
cd /userdata; exec tsp-session "$@"' knulli-es "$@"
