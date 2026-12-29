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
# Vibration
"$HOST_DIR/bin/aarch64-buildroot-linux-gnu-gcc" -O2 -Wall -Werror -s -o "$TARGET_DIR/usr/bin/tsp-rumble" "$(dirname "$0")/tsp-rumble.c"
# Programs that Knulli only has compiled, without a source or licence that we know of
for f in batteryplus fb-flush ff-rumble gpu-boost idlewatcher; do rm -f "$TARGET_DIR/usr/bin/$f"; done
rm -f "$TARGET_DIR/usr/share/knulli/services/gpu_boost" "$TARGET_DIR/etc/init.d/S21batteryplus-daemon" "$TARGET_DIR/etc/init.d/S96idlewatcher-daemon" \
	"$TARGET_DIR/usr/share/emulationstation/scripts/powermanagement-changed/restart-services.sh"
# The BIOS check before every game: as a compiled module it doesn't have to be translated each time (0.37 -> 0.22 s)
P=$(ls -d "$TARGET_DIR"/usr/lib/python3.*/site-packages); F=$P/knulli_systems.py
if ! grep -q "from knulli_systems import" "$TARGET_DIR/usr/bin/knulli-systems"; then
	sed "s/^import zipfile\$//; s/^if __name__ == '__main__':\$/def main():/; s/^\(def checkInsideZip.*\)\$/\1\n    import zipfile/" \
		"$TARGET_DIR/usr/bin/knulli-systems" > "$F"
	[ "$(grep -cE '^def main\(\):|^    import zipfile' "$F")" = 2 ]
	printf '#!/usr/bin/python3\nfrom knulli_systems import main\nmain()\n' > "$TARGET_DIR/usr/bin/knulli-systems"
fi
"$HOST_DIR/bin/python3" -m compileall -q --invalidation-mode unchecked-hash "$F"
# The version in the menu and in bug reports: ours, not Knulli's
echo "$(cat "$(dirname "$0")/version") $(date -u +%Y/%m/%d\ %H:%M)" > "$TARGET_DIR/usr/share/knulli/knulli.version"
