#!/bin/sh
# tsp-report.sh [file | --mask]: collects what is needed to look into a bug in one text file that can be read before it is sent.
# Only reads. Contains no games or their names; Wi-Fi names, keys, hardware and network addresses, serial numbers and e-mails are masked.
# --mask only masks what comes in, to test that.
O=/mnt/os; F=${1:-$O/userdata/bug-report-$(date +%Y%m%d-%H%M%S).txt}; T=$(mktemp -d /tmp/report.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT; umask 077
h() { printf '\n=== %s\n' "$1"; }
v() { for f in "$@"; do [ -r "$f" ] && printf '%s: %s\n' "$f" "$(tr -d '\0' < "$f" 2>/dev/null | head -c 300)"; done; }
l() { [ -s "$1" ] && { h "$1, last $2 lines"; tail -n "$2" "$1"; }; }

# Words to mask: network names and keys, hostname, serial number, ids. Longest first, so that no part of one is left over.
{
	sed -nE 's/^[[:space:]]*(ssid|psk|password|identity|sae_password)=//p' /etc/wpa_supplicant/*.conf
	sed -nE 's/^[^#]*(ssid|key|password|username|nickname|hostname|token)[^=]*=//p' $O/userdata/system/knulli.conf
	hostname; cat /etc/hostname /etc/machine-id $O/userdata/system/machine-id $O/userdata/system/knulli-machine-id
	find $O/userdata/roms -mindepth 2 -maxdepth 3 ! -name '*.xml' ! -name '_info*' ! -name 'images' ! -name 'videos' ! -name 'manuals' 2>/dev/null |
		sed -E 's#.*/##; s/\.[^.]{1,5}$//' | awk 'length($0) >= 6'
	tr '\0' '\n' < /proc/device-tree/serial-number; echo; cat /sys/block/mmcblk*/device/serial /sys/block/mmcblk*/device/cid
} 2>/dev/null | sed -E 's/^"(.*)"$/\1/' | awk 'length($0) >= 4 && $0 !~ /^(\(none\)|true|false|none|localhost|trimui|TRIMUI|knulli|KNULLI)$/ { print length($0) "\t" $0 }' | sort -u | sort -rn | cut -f2- > "$T/words"

mask() {
	awk -v W="$T/words" 'BEGIN { while ((getline w < W) > 0) if (w != "") k[++n] = w }
	{ for (i = 1; i <= n; i++) { out = ""; s = $0
		while (p = index(s, k[i])) { out = out substr(s, 1, p - 1) "<private>"; s = substr(s, p + length(k[i])) }
		$0 = out s } print }' |
	sed -E 's/([0-9a-fA-F]{2}[:-]){5}[0-9a-fA-F]{2}/<mac>/g
		s/([0-9]{1,3}\.){3}[0-9]{1,3}/<ip>/g
		s/([0-9a-fA-F]{1,4}:){3,7}(:?[0-9a-fA-F]{1,4})+/<ip6>/g; s/([0-9a-fA-F]{1,4}:)+:([0-9a-fA-F]{1,4}:?)+/<ip6>/g
		s/[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}/<mail>/g
		s/(ssid|SSID)[ =:].*/\1 <private>/; s/(psk|password|passphrase|token)[=:].*/\1=<private>/I
		s/(SerialNumber: ).*/\1<private>/
		s#/(userdata|mnt/os/userdata)/(roms|saves|screenshots)/([^/ ]+)/.*#/\1/\2/\3/<game>#'
}

[ "${1:-}" != --mask ] || { mask; exit; }
{
	echo "TrimUI Smart Pro bug report. Please read it before sending it."
	h versions; date; uname -a; v $O/system /etc/alpine-release $O/root/usr/share/knulli/knulli.version $O/boot-version; cat /proc/cmdline
	h uptime; uptime; v /proc/meminfo | head -8; cat /proc/swaps; df -h / $O 2>/dev/null
	h processes; ps -o comm | sort | uniq -c | sort -rn | head -40
	h "clocks, heat, power"
	v /sys/devices/system/cpu/cpufreq/policy0/scaling_governor /sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq
	for z in /sys/class/thermal/thermal_zone*; do v $z/type $z/temp; done
	for b in /sys/class/power_supply/*; do v $b/status $b/capacity $b/voltage_now $b/online; done
	v /sys/power/suspend_stats/success /sys/power/suspend_stats/fail /sys/power/suspend_stats/last_failed_dev
	h devices; sed -n 's/^N: Name=//p' /proc/bus/input/devices; cat /proc/asound/cards; ls /sys/class/drm /sys/class/net
	for m in /sys/block/mmcblk[0-9]; do v $m/device/type $m/size; done; lsmod 2>/dev/null
	h settings; grep -E '^(audio\.(volume|device|bgmusic)|display\.|system\.(batterysaver|idlewatcher|power|usbmode|toggleswitch)|wifi\.enabled|controllers\.bluetooth\.enabled|[a-z0-9_]+\.(core|emulator|gfxbackend|videomode|shaderset)=)' $O/userdata/system/knulli.conf
	l /tmp/grow.log 30; l /tmp/autostart.log 60; l /tmp/xr829.log 20; l /tmp/battery.log 20; l /var/log/battery.csv 30; l /tmp/es.log 60
	# Python's error listings are long and mostly noise: only the messages
	h "last game starts"; grep -vE '^[[:space:]]|^(Traceback|During handling|Call stack|--- Logging|Arguments)|^$|evmapy|^Message:|^(OSError: .Errno 9|FileNotFoundError: .Errno 2. No such file or directory$)' $O/userdata/system/logs/es_launch_stderr.log | uniq | tail -n 120
	h "kernel, start"; dmesg | head -n 250; h "kernel, last"; dmesg | tail -n +251 | tail -n 400
} 2>&1 | mask > "$F" || exit 1
chmod 644 "$F"; sync; echo "$F"
