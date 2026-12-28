#!/bin/sh
# emutest.sh <rom>...: launches each game from EmulationStation like a button press would. Prints the program, frames/s and
# idle CPU; full-size screenshots (grim -s garbles pixel art) in /mnt/os/root/tmp/shot-N.png
R=/mnt/os/root; T=/sys/kernel/tracing; A=http://127.0.0.1:1234; n=0
[ -e $T/trace ] || mount -t tracefs t $T
es() { chroot $R /usr/bin/curl -sf "$@"; }	# the base system has no curl
idle() { awk '/^cpu /{print $5, $2+$3+$4+$5+$6+$7+$8}' /proc/stat; }
for rom in "$@"; do
	n=$((n + 1)); es -X POST -d "$rom" $A/launch || { echo "$n ${rom##*/}: launch failed"; continue; }; sleep 11
	P=; for p in /proc/[0-9]*; do	# programs in the chroot only, not this script
		[ "$(readlink $p/root)" = $R ] || continue
		c=$(tr '\0' ' ' < $p/cmdline 2>/dev/null)
		case "$c" in *emulatorlauncher*) ;; *_libretro.so*) P=$(echo "$c" | grep -oE "[a-zA-Z0-9_-]+_libretro" | head -1) ;;
			*PPSSPP*|*mupen64plus*|*scummvm*|*OpenBOR*|*pygame*|*flycast*|*yabasanshiro*) P=$(basename "${c%% *}") ;; esac
	done
	echo > $T/trace; set -- $(idle); echo 1 > $T/events/drm/drm_vblank_event_delivered/enable; sleep 3
	echo 0 > $T/events/drm/drm_vblank_event_delivered/enable; set -- "$@" $(idle)
	f=$(grep -c delivered: $T/trace)
	sh /root/tsp-knulli.sh sh env XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-1 /opt/tsp/bin/grim /tmp/shot-$n.png
	echo "$n ${rom##*/}: ${P:-NOT RUNNING}, $((f / 3)) frames/s, $(((($3 - $1) * 100) / ($4 - $2)))% idle, $(($(cat /sys/class/thermal/thermal_zone0/temp) / 1000)) C"
	es $A/emukill >/dev/null; sleep 4
done
