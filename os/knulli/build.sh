#!/bin/sh
# build.sh <checkout> <mesa tree> [defconfig | rebuild <package>... | make arguments]: runs Buildroot for a133-mainline in Knulli's build container
# (podman build -t localhost/knulli-build -f Dockerfile). Output in <checkout>/../out, downloads and ccache beside it.
set -eu
K=$(cd "$1" && pwd); M=$(cd "$2" && pwd); shift 2
W=$(dirname "$K"); mkdir -p "$W/out" "$W/dl" "$W/ccache" "$W/home"
run() { podman run --rm --init --name knulli-tsp --userns=keep-id --security-opt label=disable -e HOME=/home/build -e BR2_DL_DIR=/dl -e BR2_CCACHE_DIR=/ccache \
	-v "$K:/build" -v "$W/out:/out" -v "$W/dl:/dl" -v "$W/ccache:/ccache" -v "$W/home:/home/build" -v "$M:/mesa:ro" -w /build localhost/knulli-build "$@"; }
if [ "${1:-}" = defconfig ]; then
	(cd "$K" && sh configs/createDefconfig.sh configs/knulli-a133-mainline)
	run make O=/out BR2_EXTERNAL=/build -C /build/buildroot knulli-a133-mainline_defconfig
elif [ "${1:-}" = rebuild ]; then
	# rebuild <package>...: Buildroot alone isn't enough. Every package has its own copy of the files of those it needs, and at the end the
	# old copies of the packages that use <package> replace its new files. So put the new files into all of them, except files that another
	# package installs itself (e.g. knulli-es-web-ui replaces some of EmulationStation's).
	shift
	for p; do run make O=/out BR2_EXTERNAL=/build -C /build/buildroot "$p-dirclean"; done
	run nice -n 15 make -j"${P:-4}" O=/out BR2_EXTERNAL=/build BR2_JLEVEL="${J:-6}" -C /build/buildroot "$@"
	cat "$W"/out/build/*/.files-list.txt | sort -u | awk -F, '{n[$2]++; o[$2]=$1} END{for(f in n) if(n[f]==1) print o[f] "," f}' > "$W/files.txt"
	for p; do
		new="$W/out/per-package/$p/target"
		sed -n "s/^$p,//p" "$W/files.txt" | while read -r f; do
			for d in "$W"/out/per-package/*/target "$W/out/target"; do
				[ "$d" = "$new" ] || [ ! -e "$d/$f" ] || cmp -s "$new/$f" "$d/$f" || cp -a --remove-destination "$new/$f" "$d/$f"
			done
		done
	done
	run nice -n 15 make O=/out BR2_EXTERNAL=/build -C /build/buildroot all
else
	# Without a target Buildroot stops at a dependency check that Knulli's packages fail (sway doesn't select wlroots): "all" skips it
	[ $# -gt 0 ] || set -- all
	# P packages at a time (BR2_PER_PACKAGE_DIRECTORIES), J jobs each
	run nice -n 15 make -j"${P:-4}" O=/out BR2_EXTERNAL=/build BR2_JLEVEL="${J:-6}" -C /build/buildroot "$@"
fi
