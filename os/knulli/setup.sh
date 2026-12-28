#!/bin/sh
# setup.sh <checkout of knulli-linux at 57afa66, with submodules>: adds the a133-mainline board to Knulli's tree.
set -eu
here=$(cd "$(dirname "$0")" && pwd); cd "$1"
git checkout -q -- Config.in package/system
cp -r "$here/configs" "$here/package" "$here/board" .
for p in "$here"/patches/*.patch; do git apply "$p"; done
echo "a133-mainline added"
