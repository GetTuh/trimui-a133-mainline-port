#!/bin/sh
# Called by the game launcher: <gameStart|gameStop> <system> <emulator> <core> <rom>
# New ports show up in the menu after PortMaster closes. PortMaster.sh does that itself, but not after an update of PortMaster: that replaces
# the script while it runs, and the shell stops with a syntax error before its end.
[ "$1" = gameStop ] || exit 0
case "$5" in */PortMaster.sh) ;; *) exit 0 ;; esac
f=/userdata/system/.local/share/PortMaster/.batocera-es-refresh
[ -e "$f" ] || exit 0
rm -f "$f"
u=http://127.0.0.1:1234
(	i=0; while [ "$(curl -s -o /dev/null -w '%{http_code}' $u/runningGame)" != 201 ] && [ $i -lt 30 ]; do sleep 0.5; i=$((i + 1)); done	# 201: no game
	curl -s $u/reloadgames ) > /dev/null 2>&1 < /dev/null &
