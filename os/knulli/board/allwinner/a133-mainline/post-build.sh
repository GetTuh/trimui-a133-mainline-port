#!/bin/sh -e
# Runs after Knulli's own post-build script: the image has no games. Knulli's free demos go, its _info.txt files and tools stay.
R=$TARGET_DIR/usr/share/knulli/datainit/roms
for s in gba megadrive nes snes prboom; do
	[ ! -d "$R/$s" ] || find "$R/$s" -mindepth 1 -maxdepth 1 ! -name _info.txt -exec rm -rf {} +
done
