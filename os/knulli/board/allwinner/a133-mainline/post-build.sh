#!/bin/sh -e
# Runs after Knulli's own post-build script: the image has no games. Knulli's free demos go, its _info.txt files and tools stay.
R=$TARGET_DIR/usr/share/knulli/datainit/roms
for s in gba megadrive nes snes prboom; do
	[ ! -d "$R/$s" ] || find "$R/$s" -mindepth 1 -maxdepth 1 ! -name _info.txt -exec rm -rf {} +
done
# mGBA doesn't need the BIOS, but the menu warned about it before every GBA game
sed -i '/^    "gba": {/,/\] }/d' "$TARGET_DIR/usr/bin/knulli-systems"
! grep -q gba_bios "$TARGET_DIR/usr/bin/knulli-systems"
# Knulli's defaults for the A133 are cores that this image doesn't have: Dreamcast, Atomiswave, Naomi and N64 games didn't start
D=$TARGET_DIR/usr/share/knulli/configgen/configgen-defaults-arch.yml
sed -i 's/flycastvl/flycast/; s/parallel_n64/mupen64plus-next/' "$D"
# The Menu button's helper
"$HOST_DIR/bin/aarch64-buildroot-linux-gnu-gcc" -O2 -Wall -Werror -s -o "$TARGET_DIR/usr/bin/tsp-menukey" "$(dirname "$0")/tsp-menukey.c"
