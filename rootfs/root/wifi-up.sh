#!/bin/sh
# wifi-up.sh [wpa_supplicant config]: connects Wi-Fi, default /etc/wpa_supplicant/home.conf
C=${1:-/etc/wpa_supplicant/home.conf}

ip link set wlan0 up
# Restart wpa_supplicant if one is running with another config (e.g. a WPA3 test
# network), otherwise this would silently leave wlan0 on that network.
for p in $(pidof wpa_supplicant); do
	tr '\0' ' ' < /proc/$p/cmdline | grep -q "$C" || { kill $p; sleep 1; }
done
pidof wpa_supplicant >/dev/null || \
	setsid wpa_supplicant -t -i wlan0 -c $C > /tmp/wpa.log 2>&1 < /dev/null &
for i in $(seq 1 20); do
	iw dev wlan0 link | grep -q Connected && break
	sleep 1
done
# Keep udhcpc running (no -q) so it renews the lease and re-acquires one after a
# reconnect; a one-shot client left wlan0 without IPv4 once the lease ran out.
# -b: carry on in the background if there is no lease after the 5 tries.
P=/run/udhcpc.wlan0.pid
[ -f $P ] && kill $(cat $P) 2>/dev/null
udhcpc -i wlan0 -t 5 -b -p $P
# Sync the clock once per connect and keep the RTC (which persists while the battery is
# connected) in step.
timeout 15 ntpd -n -q -p pool.ntp.org >/dev/null 2>&1 && hwclock -w -u
