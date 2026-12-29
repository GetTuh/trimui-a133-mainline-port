#!/bin/sh
# tsp-wifi.sh list|scanlist|apply|boot|off|on: Wi-Fi with the settings of the menu (wifi.enabled, wifi.ssid, wifi.key in knulli.conf). The menu calls it
# through os/layer/usr/bin/knulli-wifi. A network in /etc/wpa_supplicant/home.conf (wifi-boot.sh) goes first at the start.
S=/mnt/os/userdata/system/knulli.conf; C=/etc/wpa_supplicant/menu.conf; H=/etc/wpa_supplicant/home.conf
get() { sed -n "s/^$1=//p" $S 2>/dev/null | tail -1; }
down() { for p in $(pidof wpa_supplicant) $(cat /run/udhcpc.wlan0.pid 2>/dev/null); do kill $p 2>/dev/null; done; rm -f /run/udhcpc.wlan0.pid
	# wifi-up.sh doesn't start a new one while the old one is still ending: then nothing connects
	i=0; while pidof wpa_supplicant >/dev/null && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); [ $i != 30 ] || killall -9 wpa_supplicant; done
	ip addr flush dev wlan0; }
apply() {
	[ -e /sys/class/net/wlan0 ] || return 1
	down; [ "$(get wifi.enabled)" = 1 ] || return 0
	ssid=$(get wifi.ssid); key=$(get wifi.key); ip link set wlan0 up; [ -n "$ssid" ] || return 0
	umask 077
	{	echo "ctrl_interface=/var/run/wpa_supplicant"; echo "network={"
		echo "	scan_ssid=1"; echo "	ssid=$(printf %s "$ssid" | od -An -v -tx1 | tr -d ' \n')"	# as hex: any character is fine
		if [ -z "$key" ]; then echo "	key_mgmt=NONE"
		elif [ ${#key} = 64 ]; then echo "	psk=$key"
		else printf '\tpsk="%s"\n' "$key"; fi
		echo "}"; } > $C
	/root/wifi-up.sh $C
}
case "$1" in
list|scanlist)
	ip link set wlan0 up; [ "$1" = list ] && iw dev wlan0 scan dump > /tmp/scan.txt 2>/dev/null
	[ -s /tmp/scan.txt ] && [ "$1" = list ] || for i in 1 2 3; do iw dev wlan0 scan > /tmp/scan.txt 2>/dev/null && break; sleep 1; done
	# iw writes other characters as \xNN
	sed -n 's/^	SSID: //p' /tmp/scan.txt | grep -v '^\(\\x00\)*$' | sort -u | while IFS= read -r l; do printf '%b\n' "$l"; done ;;
apply) apply ;;
boot) [ -f $H ] || apply ;;
off) down; ip link set wlan0 down ;;	# aeroplane mode (knulli-planemode)
on) ip link set wlan0 up; if [ -f $H ]; then /root/wifi-up.sh; else apply; fi ;;
esac
