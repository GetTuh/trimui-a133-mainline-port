#!/bin/sh
# mkcard.sh <rootfs.squashfs of os/knulli> <Image> <dtb> <u-boot-sunxi-with-spl.bin> <xr829_bt_up> <out folder> [licences.tar.gz]: one file for a whole SD card.
# licences.tar.gz: the folder legal-info/licenses that Buildroot makes, needed for a release.
# Built only from this repo and these files, never from a used card. Needs podman or docker. Write it with any flasher; the first start lets
# the last partition fill the card (tsp-grow.sh) and copies the Wi-Fi firmware from the console (rootfs/etc/xr829-firmware.sh).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd); mkdir -p "$6"; out=$(cd "$6" && pwd); C=$(command -v podman || command -v docker)
in=$out/in; rm -rf "$in"; mkdir -p "$in"
cp "$1" "$in/a133"; cp "$2" "$in/Image"; cp "$3" "$in/sun50i-a133-trimui-smartpro.dtb"; cp "$4" "$in/u-boot-sunxi-with-spl.bin"; cp "$5" "$in/xr829_bt_up"
[ -z "${7:-}" ] || cp "$7" "$in/licences.tar.gz"
$C run --rm --security-opt label=disable -v "$repo:/repo:ro" -v "$in:/in" -v "$out:/out" docker.io/library/alpine:3.22 sh -eu -c '
apk add -q --no-cache bash e2fsprogs sfdisk dosfstools mtools tar coreutils
A=https://dl-cdn.alpinelinux.org/alpine/v3.22/releases/aarch64; r=/r/root; t=/r/os; mkdir -p $r $t/boot
wget -q -O - $A/alpine-minirootfs-3.22.8-aarch64.tar.gz | tar xz -C $r
cp /etc/apk/repositories $r/etc/apk/repositories
apk add -q --root $r --arch aarch64 --keys-dir $r/etc/apk/keys --no-scripts --no-cache dropbear dropbear-scp openssh-sftp-server wpa_supplicant iw \
	iproute2 alsa-utils dbus bluez hostapd dnsmasq e2fsprogs e2fsprogs-extra sfdisk partx tzdata util-linux-misc findutils
cp -r /repo/rootfs/etc/. $r/etc/; cp -r /repo/rootfs/root/. $r/root/
cp /repo/os/tsp-autostart.sh /repo/os/tsp-grow.sh /repo/os/tsp-battery.sh /repo/os/tsp-report.sh $r/etc/; cp /repo/os/tsp-knulli.sh /repo/os/knulli-es.sh $r/root/
mkdir -p $r/root/bt $r/root/.ssh $r/etc/wpa_supplicant $r/etc/dropbear $r/lib/firmware/xr829 $r/mnt/os $r/mnt/data $r/usr/share/licenses
cp /in/xr829_bt_up $r/root/bt/; cp -r /repo/licenses $r/usr/share/licenses/tsp
chmod +x $r/etc/*.sh $r/root/*.sh $r/root/bt/xr829_bt_up; chmod 700 $r/root $r/root/.ssh; echo trimui > $r/etc/hostname
# SSH takes keys only and there are none: nobody can log in until the owner adds one
[ ! -e $r/root/.ssh/authorized_keys ]; [ ! -e $r/etc/wpa_supplicant/home.conf ]
grep -q tsp-grow $r/etc/inittab || sed -i "s#^ttyS0:#::sysinit:/bin/sh -c \"/etc/tsp-grow.sh > /tmp/grow.log 2>\&1\"\n&#" $r/etc/inittab
grep -q tsp-autostart $r/etc/inittab || echo "::once:/etc/tsp-autostart.sh" >> $r/etc/inittab
chown -R 0:0 $r
cp $r/lib/apk/db/installed /in/alpine-installed
mkfs.ext4 -q -L TRIMUIROOT -d $r /in/rootfs.ext4 250M
[ ! -e /in/licences.tar.gz ] || cp /in/licences.tar.gz $t/licences-of-all-packages.tar.gz
cp /in/a133 $t/boot/a133; echo a133 > $t/system
mkfs.ext4 -q -L TSPOS -m 0 -d $t /in/os.ext4 $(($(stat -c %s /in/a133) / 1048576 + 400))M
ART=/in OUT=/out BOARD=/repo/image bash /repo/image/assemble_image.sh /in/rootfs.ext4 /in/os.ext4
echo "--- inittab"; grep -v "^#" $r/etc/inittab; echo "--- sizes"; du -sm $r'
[ ! -e "$in/alpine-installed" ] || mv "$in/alpine-installed" "$out/"
rm -rf "$in" "$out/boot.fat32.img"; mv "$out/trimui-mainline.img" "$out/squeezers-os-$(cat "$(dirname "$0")/knulli/board/allwinner/a133-mainline/version")-trimui-smart-pro.img"; ls -la "$out"
