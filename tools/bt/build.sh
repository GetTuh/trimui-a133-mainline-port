#!/bin/sh
# Cross-builds the static uploader for the Bluetooth firmware. os/release.sh does the same in a container.
set -eu
cd "$(dirname "$0")"; aarch64-linux-gnu-gcc -O2 -static -o xr829_bt_up xr829_bt_up.c
