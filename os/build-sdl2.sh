#!/bin/sh
# build-sdl2.sh <SDL2 source> <Knulli tree> <build dir> <cmake toolchain file> [cmake options...]
# SDL2 with Knulli's patches, for Wayland. The source is patched, so use a fresh copy.
# SDL_OPENGL has to be off: RetroArch doesn't ask for GLES and Knulli has no desktop libGL.
set -e
S=$1; K=$(cd "$2" && pwd); B=$3; T=$4; shift 4
for p in $(ls "$K"/board/patches/sdl2/*.patch | LC_ALL=C sort); do patch -d "$S" -p1 -s -N --no-backup-if-mismatch < "$p"; done
cmake -S "$S" -B "$B" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$T" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib \
	-DSDL_X11=OFF -DSDL_WAYLAND=ON -DSDL_KMSDRM=ON -DSDL_WAYLAND_LIBDECOR=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF "$@"
ninja -C "$B"
