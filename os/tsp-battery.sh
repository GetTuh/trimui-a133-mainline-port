#!/bin/sh
# tsp-battery.sh [battery folder] [knulli-shutdown option] [seconds]: warns at 10% and 5% (message and vibration), and turns the console off cleanly
# before the battery is empty; a running game is ended first, so it can save. The arguments are for tests. Started by tsp-autostart.sh.
B=${1:-/sys/class/power_supply/axp20x-battery}; how=${2:--s}; t=${3:-30}; warned=100; low=0; n=0
# On battery, every 2 minutes: time, percent, microvolts, brightness, load
LOG=/var/log/battery.csv; mkdir -p /var/log; touch $LOG
[ "$(wc -c < $LOG)" -lt 300000 ] || { tail -n 2000 $LOG > $LOG.new; mv $LOG.new $LOG; }
in_menu() { sh /root/tsp-knulli.sh sh "$@" >/dev/null 2>&1; }
while sleep $t; do
	read -r c < $B/capacity && read -r s < $B/status && read -r v < $B/voltage_now || continue
	[ "$s" = Discharging ] || { warned=100; low=0; continue; }
	n=$((n + 1)); [ $((n % 4)) = 1 ] && echo "$(date +%s) $c $v $(cat /sys/class/backlight/*/brightness | head -1) $(cut -d' ' -f1 /proc/loadavg)" >> $LOG
	for l in 10 5; do
		if [ $c -le $l ] && [ $warned -gt $l ]; then
			warned=$l; echo "$(date): $c%, $v uV"; in_menu curl -s http://localhost:1234/notify -d "Battery low: $c%"; in_menu knulli-rumble 0.4
		fi
	done
	# Two readings in a row: the voltage drops for a moment under load
	if [ $c -le 2 ] || [ $v -lt 3300000 ]; then low=$((low + 1)); else low=0; fi
	if [ $low -ge 2 ]; then
		echo "$(date): empty ($c%, $v uV), turning off"; sync
		( sleep 45; sync; [ $how = -r ] && reboot || poweroff ) &	# if the menu doesn't react
		in_menu knulli-shutdown $how; exit
	fi
done
