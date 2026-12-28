#!/bin/bash
# sway 1.9 of Ubuntu 24.04 with the rotation fix, cross-built
# In an amd64 ubuntu:24.04 container, with sway 1.9 plus patches/sway in /w/sway-1.9. Result: /w/sway, goes to /opt/tsp/libexec/sway
set -e
export DEBIAN_FRONTEND=noninteractive
sed -i 's/^Types: deb$/Types: deb\nArchitectures: amd64/' /etc/apt/sources.list.d/ubuntu.sources
printf 'Types: deb\nArchitectures: arm64\nURIs: http://ports.ubuntu.com/ubuntu-ports/\nSuites: noble noble-updates\nComponents: main universe\nSigned-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg\n' > /etc/apt/sources.list.d/arm64.sources
dpkg --add-architecture arm64; apt-get -qq update
apt-get -qq install -y --no-install-recommends meson ninja-build gcc-aarch64-linux-gnu pkg-config libwayland-bin wayland-protocols > /tmp/apt.log 2>&1 || { tail -5 /tmp/apt.log; exit 1; }
apt-get -qq install -y --download-only --no-install-recommends libwlroots-dev:arm64 libjson-c-dev:arm64 libpcre2-dev:arm64 libpango1.0-dev:arm64 libcairo2-dev:arm64 libinput-dev:arm64 libevdev-dev:arm64 libxkbcommon-dev:arm64 libwayland-dev:arm64 libpixman-1-dev:arm64 libdrm-dev:arm64 libudev-dev:arm64 libsystemd-dev:arm64 libgles-dev:arm64 libegl-dev:arm64 libxcb-icccm4-dev:arm64 libxcb-ewmh-dev:arm64 libc6-dev:arm64 >/tmp/apt.log 2>&1 || { tail -5 /tmp/apt.log; exit 1; }
mkdir -p /sys2; for d in /var/cache/apt/archives/*_arm64.deb /var/cache/apt/archives/*_all.deb; do dpkg -x $d /sys2; done
cp -a /sys2/usr/lib/aarch64-linux-gnu /usr/lib/; cp -an /sys2/usr/include/. /usr/include/; cp -an /sys2/usr/share/pkgconfig/. /usr/share/pkgconfig/ 2>/dev/null || true
ln -sfn aarch64-linux-gnu/ld-linux-aarch64.so.1 /usr/lib/ld-linux-aarch64.so.1
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
printf "[binaries]\nc='aarch64-linux-gnu-gcc'\nar='aarch64-linux-gnu-ar'\nstrip='aarch64-linux-gnu-strip'\npkg-config='pkg-config'\n[host_machine]\nsystem='linux'\ncpu_family='aarch64'\ncpu='aarch64'\nendian='little'\n" > /tmp/cross
cd /w/sway-1.9; rm -rf b; meson setup b --cross-file /tmp/cross --prefix=/usr --buildtype=release -Dwerror=false -Dman-pages=disabled -Dgdk-pixbuf=disabled -Dtray=disabled -Dswaybar=false -Dswaynag=false -Ddefault-wallpaper=false > /tmp/m.log 2>&1 || { tail -15 /tmp/m.log; exit 1; }
ninja -C b sway/sway | tail -3; aarch64-linux-gnu-strip -o /w/sway b/sway/sway; ls -la /w/sway
