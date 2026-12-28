#!/bin/sh
# vab.sh: what costs power? Compares the battery voltage of states in turns (mV; higher = less power). 4 idle->4 busy cores is about -48 mV.
# The AXP717 can't measure the discharge current, "current_now" is only for charging.
B=/sys/class/power_supply/axp20x-battery/uevent; BL=/sys/class/backlight/backlight/brightness; P=/sys/devices/system/cpu/cpufreq/policy0; R=/mnt/os/root
v() { sleep 1.5; s=0; i=0; while [ $i -lt 14 ]; do u=$(sed -n 's/^POWER_SUPPLY_VOLTAGE_NOW=//p' $B); s=$((s + u / 100)); i=$((i+1)); sleep 0.25; done; echo "$1 $((s / 14))" >> /tmp/vab.txt; }
ES=$(pidof emulationstation); b0=$(cat $BL); : > /tmp/vab.txt
for r in 1 2 3; do
v menu; kill -STOP $ES; v menu_not_drawing; kill -CONT $ES
echo 200 > $BL; v backlight_200; echo $b0 > $BL
echo 1200000 > $P/scaling_max_freq; v max_1200MHz; echo 2000000 > $P/scaling_max_freq
v menu
done
awk '{s[$1]+=$2; n[$1]++; if(!($1 in lo)||$2<lo[$1])lo[$1]=$2; if($2>hi[$1])hi[$1]=$2} END{for(k in s) printf "%-18s %.1f mV (%.1f..%.1f) vs menu %+.1f\n", k, s[k]/n[k]/10, lo[k]/10, hi[k]/10, (s[k]/n[k]-s["menu"]/n["menu"])/10}' /tmp/vab.txt; echo "backlight was $b0"
