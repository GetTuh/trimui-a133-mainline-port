#!/bin/sh
# sysinit, before Wi-Fi and Bluetooth: the XR829's firmware has no licence that allows passing it on, so it isn't in the image. It is copied
# once from the stock system on the console's own internal storage, which is only read: locked first, and mounted without journal replay.
F=/lib/firmware/xr829; D=/sys/bus/sdio/drivers/xradio_wlan
N="boot_xr829.bin fw_xr829.bin sdd_xr829.bin fw_xr829_bt.bin"
missing() { for f in $N; do [ -s $F/$f ] || return 0; done; return 1; }
if missing; then
	for b in /sys/block/mmcblk?; do
		[ "$(cat $b/device/type)" = MMC ] || continue	# MMC: soldered in. SD: the card
		for u in $b/${b##*/}p*/uevent; do
			grep -qx PARTNAME=rootfs $u || continue
			p=${u%/uevent}; p=/dev/${p##*/}; m=/tmp/stock-ro
			blockdev --setro $p && [ "$(blockdev --getro $p)" = 1 ] || continue
			mkdir -p $m $F; mount -t ext4 -o ro,noload $p $m || continue
			for f in $N; do cp $m/lib/firmware/$f $F/$f.new && mv $F/$f.new $F/$f; done
			umount $m; sync; echo "XR829 firmware copied from $p"
		done
	done
fi
[ -s $F/fw_xr829.bin ] || { echo "no XR829 firmware: no Wi-Fi and Bluetooth"; exit 1; }
# The driver is in the kernel and looked for its firmware before the card was mounted: let it try again
[ -e /sys/class/net/wlan0 ] && exit 0
for d in /sys/bus/sdio/devices/*; do
	[ -e $d/driver ] || echo ${d##*/} > $D/bind 2>/dev/null
done
[ -e /sys/class/net/wlan0 ] && echo "wlan0 is there"
