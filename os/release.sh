#!/bin/sh
# release.sh <work folder> [step...]: builds the whole card image from this repository and collects its sources. See docs/build.md.
# Steps, all of them in this order without an argument: containers kernel boot mesa knulli sources card
# Each step can be repeated alone. Needs podman, git, curl and about 150 GB. Two variables limit the load: P (packages at a time), J (jobs each).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd); mkdir -p "$1"; W=$(cd "$1" && pwd); shift
[ $# -gt 0 ] || set -- containers kernel boot mesa knulli sources card
export P="${P:-4}" J="${J:-6}"
LINUX=v7.3.4; TFA=6a164dda7208d3f2c0a5c4a1681db5ec37532bf5; UBOOT=6073c36b2c8d39afe3ecc789b281667a3ddebc70; MESA=01bab9302a6bf0a082c7ba8c49d74427cf10b0cf; KNULLI=57afa662009641d181f57241bcc480119b131530
FW=rogue_22.102.54.38_v1.fw; FWSUM=b571cdd90312c20fe87f14aae43484f7279859921ae3abe58e935412040c7f98
X=aarch64-linux-gnu-; C=localhost/tsp-cross
cross() { podman run --rm --security-opt label=disable -v "$W:/w" -w "/w/$1" $C sh -euc "$2"; }
again() { n=0; until "$@"; do n=$((n + 1)); [ $n -lt 10 ] || return 1; echo "again in 30 s: $1 $2"; sleep 30; done; }  # for downloads
# tree <name> <url> <commit or tag> <patch folder>: a fresh checkout with our patches. The same names and dates every time give the same commit.
tree() {
	[ ! -e "$W/$1/.release-done" ] || return 0
	rm -rf "$W/$1"; git init -q "$W/$1"; git -C "$W/$1" remote add origin "$2"
	# a short commit id can't be fetched alone
	again git -C "$W/$1" fetch -q --depth 1 origin "$3"
	git -C "$W/$1" checkout -q "$(git -C "$W/$1" rev-parse -q --verify "$3^{commit}" || echo FETCH_HEAD)"
	git -C "$W/$1" -c user.name=release -c user.email=release@example.invalid am -q --committer-date-is-author-date "$4"/*.patch
	touch "$W/$1/.release-done"; echo .release-done >> "$W/$1/.git/info/exclude"
}
for step; do
echo "== $step, $(date +%H:%M)"
case $step in
containers)
	again podman build -q -t $C -f "$repo/os/Containerfile" "$repo/os" ;;
kernel)
	tree linux https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git $LINUX "$repo/patches/linux"
	mkdir -p "$W/linux/firmware/powervr"; f=$W/linux/firmware/powervr/$FW
	[ -e "$f" ] || again curl -fsSL -o "$f" "https://gitlab.freedesktop.org/imagination/linux-firmware/-/raw/powervr/powervr/$FW"
	echo "$FWSUM  $f" | sha256sum -c --quiet
	cp "$repo/patches/linux/trimui-a133-smartpro_defconfig" "$W/linux/arch/arm64/configs/"
	cross linux "export ARCH=arm64 CROSS_COMPILE=$X KBUILD_BUILD_USER=release KBUILD_BUILD_HOST=release
		make -s trimui-a133-smartpro_defconfig; make -s -j$((P * J)) Image allwinner/sun50i-a133-trimui-smartpro.dtb" ;;
boot)
	tree tf-a https://github.com/ARM-software/arm-trusted-firmware.git $TFA "$repo/patches/tf-a"
	tree u-boot https://source.denx.de/u-boot/u-boot.git $UBOOT "$repo/patches/u-boot"
	cross tf-a "make -s -j$J CROSS_COMPILE=$X PLAT=sun50i_a133 bl31"
	cross u-boot "make -s trimui-smartpro_defconfig; make -s -j$J CROSS_COMPILE=$X BL31=/w/tf-a/build/sun50i_a133/release/bl31.bin"
	cp "$repo/tools/bt/xr829_bt_up.c" "$W/"; cross . "${X}gcc -O2 -static -o xr829_bt_up xr829_bt_up.c" ;;
mesa)
	tree mesa https://gitlab.freedesktop.org/mesa/mesa.git $MESA "$repo/patches/mesa" ;;  # Buildroot compiles it
knulli)
	K=$W/knulli/src
	if [ ! -e "$K/.release-done" ]; then
		rm -rf "$K"; mkdir -p "$W/knulli"; git init -q "$K"; git -C "$K" remote add origin https://github.com/knulli-cfw/knulli-linux
		again git -C "$K" fetch -q --depth 1 origin $KNULLI; git -C "$K" checkout -q $KNULLI
		again git -C "$K" submodule --quiet update --init --depth 1
		again podman build -q -t localhost/knulli-build -f "$K/Dockerfile" "$K/scripts"
		sh "$repo/os/knulli/setup.sh" "$K"; touch "$K/.release-done"
	fi
	sh "$repo/os/knulli/build.sh" "$K" "$W/mesa" > "$W/knulli.log" 2>&1 || { tail -5 "$W/knulli.log"; exit 1; } ;;
sources)
	sh "$repo/os/sources.sh" "$W" ;;
card)
	tar czf "$W/licences.tar.gz" -C "$W/knulli/out/legal-info" licenses
	B=$W/linux/arch/arm64/boot
	sh "$repo/os/mkcard.sh" "$W/knulli/out/images/rootfs.squashfs" "$B/Image" "$B/dts/allwinner/sun50i-a133-trimui-smartpro.dtb" \
		"$W/u-boot/u-boot-sunxi-with-spl.bin" "$W/xr829_bt_up" "$W/release" "$W/licences.tar.gz" > "$W/card.log" 2>&1 || { tail -5 "$W/card.log"; exit 1; }
	sh "$repo/os/sources.sh" "$W" alpine
	(cd "$W/release" && sha256sum *.img sources/* > SHA256SUMS; ls -la . sources) ;;
*) echo "unknown step $step" >&2; exit 1 ;;
esac
done
echo "== done, $(date +%H:%M)"
