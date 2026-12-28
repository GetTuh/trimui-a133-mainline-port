#!/bin/sh
# tsp-grow.sh (sysinit, before the TSPOS partition is mounted): lets it fill the card. Does nothing once it does. Can be interrupted: every
# step looks at what is there. Only ever touches the SD card that has the label.
P=$(findfs LABEL=TSPOS) || exit 0
p=${P#/dev/}; d=${p%p*}; n=${p##*p}; S=/sys/block/$d
[ "$(cat $S/device/type)" = SD ] || { echo "$P isn't on an SD card"; exit 1; }
grep -q "^$P " /proc/mounts && { echo "$P is mounted"; exit 1; }
[ -e $S/${d}p$((n + 1)) ] && exit 0	# not the last partition: somebody else's layout
end=$(($(cat $S/$p/start) + $(cat $S/$p/size))); all=$(cat $S/size)
if [ $((all - end)) -gt 65536 ]; then	# more than 32 MB free behind it
	echo "growing partition $n of $d"
	echo ',+' | sfdisk -q --no-reread --no-tell-kernel --force -N $n /dev/$d || exit 1
	partx -u --nr $n /dev/$d || exit 1
fi
set -- $(dumpe2fs -h $P 2>/dev/null | awk -F: '/^Block count/{c=$2} /^Block size/{s=$2} END{print c, s}')
[ $(($(cat $S/$p/size) / 2048 - $1 * $2 / 1048576)) -gt 16 ] || exit 0
echo "growing the file system on $P"
e2fsck -fp $P; [ $? -le 1 ] || exit 1
resize2fs $P
