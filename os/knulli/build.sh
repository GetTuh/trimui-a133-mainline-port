#!/bin/sh
# build.sh <checkout> <mesa tree> [make arguments]: runs Buildroot for a133-mainline in Knulli's build container
# (podman build -t localhost/knulli-build -f Dockerfile). Output in <checkout>/../out, downloads and ccache beside it.
set -eu
K=$(cd "$1" && pwd); M=$(cd "$2" && pwd); shift 2
W=$(dirname "$K"); mkdir -p "$W/out" "$W/dl" "$W/ccache" "$W/home"
run() { podman run --rm --init --name knulli-tsp --userns=keep-id --security-opt label=disable -e HOME=/home/build -e BR2_DL_DIR=/dl -e BR2_CCACHE_DIR=/ccache \
	-v "$K:/build" -v "$W/out:/out" -v "$W/dl:/dl" -v "$W/ccache:/ccache" -v "$W/home:/home/build" -v "$M:/mesa:ro" -w /build localhost/knulli-build "$@"; }
if [ "${1:-}" = defconfig ]; then
	(cd "$K" && sh configs/createDefconfig.sh configs/knulli-a133-mainline)
	run make O=/out BR2_EXTERNAL=/build -C /build/buildroot knulli-a133-mainline_defconfig
else
	# Without a target Buildroot stops at a dependency check that Knulli's packages fail (sway doesn't select wlroots): "all" skips it
	[ $# -gt 0 ] || set -- all
	# P packages at a time (BR2_PER_PACKAGE_DIRECTORIES), J jobs each
	run nice -n 15 make -j"${P:-4}" O=/out BR2_EXTERNAL=/build BR2_JLEVEL="${J:-6}" -C /build/buildroot "$@"
fi
