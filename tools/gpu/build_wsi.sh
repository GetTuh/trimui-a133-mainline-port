#!/bin/sh
# Builds vkwsi (swapchain test, see wsitest.sh) in the Mesa build container, sources in /work/vkt
set -e; cd /work/vkt
glslangValidator -V --vn split_vert -o split_vert.h split.vert >/dev/null
glslangValidator -V --vn ra_pc_frag -o ra_pc_frag.h ra_pc.frag >/dev/null
glslangValidator -V --vn wsi_tex_frag -o wsi_tex_frag.h wsi_tex.frag >/dev/null
X=/usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml
wayland-scanner client-header $X xdg-shell-client.h; wayland-scanner private-code $X xdg-shell.c
S=/work/sysroot-noble; clang --target=aarch64-linux-gnu --sysroot=$S -fuse-ld=lld -O2 -Wall -Wno-unused-parameter -I/work/mesa/include -o vkwsi vkwsi.c xdg-shell.c $S/usr/lib/aarch64-linux-gnu/libvulkan.so.1 $S/usr/lib/aarch64-linux-gnu/libwayland-client.so.0
