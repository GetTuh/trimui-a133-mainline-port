#!/bin/sh
# Writes a bug report without private data to the card (os/tsp-report.sh, which runs in the base system) and says where it is.
f=$(chroot /proc/1/root /bin/sh /etc/tsp-report.sh 2>/dev/null) && m="Bug report saved on the card: ${f##*/}. Please read it before you send it." || m="The bug report couldn't be written."
curl -s -m 5 http://localhost:1234/notify -d "$m" >/dev/null 2>&1 || true
echo "$m"
