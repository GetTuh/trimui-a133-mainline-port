#!/bin/sh
# sysinit: connect Wi-Fi at boot if /etc/wpa_supplicant/home.conf exists (not in the repo:
# it holds the network's password) and show the address on the panel. SSH is started by
# usb-net.sh and listens on every interface. Runs in the background so boot doesn't wait.
[ -f /etc/wpa_supplicant/home.conf ] || exit 0
(
	for i in $(seq 1 30); do
		[ -e /sys/class/net/wlan0 ] && break
		sleep 1
	done
	/root/wifi-up.sh
	for i in $(seq 1 30); do
		IP=$(ip -4 -o addr show dev wlan0 | awk '{sub("/.*", "", $4); print $4; exit}')
		[ -n "$IP" ] && break
		sleep 1
	done
	echo "Wi-Fi: ${IP:-no address, see /tmp/wpa.log}   SSH: root@${IP:-10.55.0.2}" > /dev/tty0
) > /tmp/wifi-boot.log 2>&1 < /dev/null &
