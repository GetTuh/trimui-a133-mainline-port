# light.sh <rom>...: frames/s, idle CPU and mean clock of a game at several CPU limits, set while it runs
exec > /tmp/light.log 2>&1; R=/mnt/os/root; T=/sys/kernel/tracing; A=http://127.0.0.1:1234; P=/sys/devices/system/cpu/cpufreq/policy0; es() { chroot $R /usr/bin/curl -sf -m 5 "$@"; }
[ -e $T/trace ] || mount -t tracefs t $T; idle() { awk '/^cpu /{print $5, $2+$3+$4+$5+$6+$7+$8}' /proc/stat; }; trap 'echo 2000000 > $P/scaling_max_freq; echo END' EXIT; sh /root/pad.sh 0 305; sleep 1
for rom; do es -X POST -d "$rom" $A/launch >/dev/null; sleep 9; es $A/runningGame | grep -q '"path"' || { echo "${rom##*roms/}: NOT RUNNING"; continue; }
l="${rom##*roms/}:"; for c in 2000 1200 816 1200 2000; do echo ${c}000 > $P/scaling_max_freq; sleep 1; echo > $T/trace; set -- $(idle); echo 1 > $T/events/drm/drm_vblank_event_delivered/enable; a=$(cut -d' ' -f1 /proc/uptime); m=0; for i in 1 2 3 4 5 6 7 8; do m=$((m+$(cat $P/scaling_cur_freq)/1000)); sleep 0.25; done
echo 0 > $T/events/drm/drm_vblank_event_delivered/enable; b=$(cut -d' ' -f1 /proc/uptime); set -- "$@" $(idle); f=$(grep -c delivered: $T/trace); l="$l
   $c: $(awk "BEGIN{printf \"%.0f\", $f/($b-$a)}") frames/s, $(((($3-$1)*100)/($4-$2)))% idle, mean $((m/8)) MHz"; done; echo "$l"; es $A/emukill >/dev/null; sleep 4; done
