#!/bin/sh
# setup.sh <checkout of knulli-linux at 57afa66, with submodules>: adds the a133-mainline board to Knulli's tree.
# Not while a build runs. The scripts in os/layer are shared with the variant that uses Knulli's ready-made image.
set -eu
here=$(cd "$(dirname "$0")" && pwd); cd "$1"
layer=${LAYER:-$here/../layer}; pad=${PAD:-$here/../es_input_entry.xml}
in=package/emulationstation/knulli-emulationstation/controllers/es_input.cfg
git checkout -q -- Config.in package/system package/utils/vaixterm package/boot/knulli-initramfs "$in"
git -C buildroot checkout -q -- package/wayland-protocols
cp -r "$here/configs" "$here/package" "$here/board" .
cp -r "$layer/." board/allwinner/a133-mainline/fsoverlay/
for p in "$here"/patches/*.patch; do git apply "$p"; done
[ "$(grep -c '</inputList>' "$in")" = 1 ] || { echo "$in: expected one </inputList>" >&2; exit 1; }
grep -v '</inputList>' "$in" > "$in.new"; cat "$pad" >> "$in.new"; printf '\n</inputList>\n' >> "$in.new"; mv "$in.new" "$in"
echo "a133-mainline added"
