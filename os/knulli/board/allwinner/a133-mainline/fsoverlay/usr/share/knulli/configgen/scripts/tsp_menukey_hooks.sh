#!/bin/sh
# Called by the game launcher: <gameStart|gameStop> <system> <emulator> <core> <rom>
# A short press of Menu alone opens RetroArch's quick menu (Shift + F1) or PPSSPP's pause menu (F9). Both keys are set by configgen.
killall -q tsp-menukey
[ "$1" = gameStart ] || exit 0
case $3 in
	libretro) tsp-menukey 42 59 > /dev/null 2>&1 < /dev/null & ;;
	ppsspp) tsp-menukey 67 > /dev/null 2>&1 < /dev/null & ;;
esac
exit 0
