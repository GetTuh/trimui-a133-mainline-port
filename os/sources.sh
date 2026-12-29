#!/bin/sh
# sources.sh <work folder of release.sh> [alpine]: puts the source code of everything in the card image into release/sources.
# Without "alpine": kernel, boot loader, driver, Knulli and all Buildroot packages. With it: the packages of the base system, whose versions
# are known after the card file was made (release/alpine-installed).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd); W=$(cd "$1" && pwd); O=$W/release/sources; mkdir -p "$O"
split_big() { split -b 1900M -d -a 1 - "$O/$1.part"; [ -e "$O/$1.part1" ] || mv "$O/$1.part0" "$O/$1"; }  # GitHub takes files up to 2 GB

if [ "${2:-}" = alpine ]; then
	rm -rf "$W/alpine-src"; mkdir -p "$W/alpine-src"
	podman run --rm --security-opt label=disable -v "$W:/w" docker.io/library/alpine:3.22 sh -euc '
	apk add -q --no-cache abuild git curl tar
	awk -F: "/^o:/{o=\$2} /^c:/{c=\$2} /^\$/{if(o)print o,c; o=\"\"}" /w/release/alpine-installed | sort -u > /tmp/list
	git init -q /aports; cd /aports; git remote add origin https://gitlab.alpinelinux.org/alpine/aports.git
	git config extensions.partialClone origin; git config remote.origin.promisor true; git config remote.origin.partialclonefilter blob:none
	export SRCDEST=/tmp/dist DISTFILES_MIRROR=https://distfiles.alpinelinux.org/distfiles/v3.22; mkdir -p $SRCDEST
	while read -r o c; do
		git fetch -q --depth 1 --filter=blob:none origin "$c"
		d=; for r in main community; do [ -z "$(git ls-tree "$c" "$r/$o")" ] || d=$r/$o; done
		[ -n "$d" ] || { echo "NO RECIPE: $o $c"; exit 1; }
		rm -rf /tmp/one; mkdir /tmp/one; git archive "$c" "$d" | tar x -C /tmp/one
		mkdir -p "/w/alpine-src/$o"; cp -r "/tmp/one/$d/." "/w/alpine-src/$o/"
		cd "/tmp/one/$d"; rm -rf $SRCDEST/*; abuild -F fetch > /tmp/f.log 2>&1 || { tail -4 /tmp/f.log; echo "NO SOURCE: $o"; exit 1; }
		find $SRCDEST -type f -exec cp {} "/w/alpine-src/$o/" \;; cd /aports; echo "$o $c" >> /w/alpine-src/PACKAGES
	done < /tmp/list'
	tar cf "$O/alpine-packages.tar" -C "$W" alpine-src; rm -rf "$W/alpine-src"
	exit 0
fi

for t in linux tf-a u-boot mesa; do git -C "$W/$t" archive --prefix="$t/" HEAD | xz -T4 -3 > "$O/$t.tar.xz"; done
git -C "$repo" archive --prefix=trimui-a133/ HEAD | xz -T4 -3 > "$O/this-repository.tar.xz"
tar cJf "$O/knulli-buildroot.tar.xz" --exclude-vcs -C "$W/knulli" src

# Buildroot's own collection. It stops at packages whose licence text doesn't match the recipe's checksum, so go on after those (-k) and take
# the sources of what is missing from the download folder.
K=$W/knulli
run() { podman run --rm --init --userns=keep-id --security-opt label=disable -e HOME=/home/build -e BR2_DL_DIR=/dl -e BR2_CCACHE_DIR=/ccache \
	-v "$K/src:/build" -v "$K/out:/out" -v "$K/dl:/dl" -v "$K/ccache:/ccache" -v "$K/home:/home/build" -v "$W/mesa:/mesa:ro" -w /build localhost/knulli-build "$@"; }
rm -rf "$K/out/legal-info"
run make -k O=/out BR2_EXTERNAL=/build -C /build/buildroot legal-info > "$W/legal.log" 2>&1 || true
[ -d "$K/out/legal-info/sources" ] || { tail -5 "$W/legal.log"; exit 1; }
run make -s --no-print-directory O=/out BR2_EXTERNAL=/build -C /build/buildroot show-info > "$W/info.json"
python3 - "$W/info.json" "$K" > "$W/sources-report.txt" <<'P'
import json, os, shutil, sys
info = json.load(open(sys.argv[1])); K = sys.argv[2]; src = K + '/out/legal-info/sources'; missing = 0
for name, p in sorted(info.items()):
    if p.get('type') != 'target' or p.get('virtual') or not p.get('downloads'): continue
    d = '%s/%s-%s' % (src, name, str(p.get('version', '')).replace('/', '_'))
    if os.path.isdir(d) and os.listdir(d): continue
    if p.get('redistributable') is False: print('not redistributable, left out:', name); continue
    os.makedirs(d, exist_ok=True)
    for f in p['downloads']:
        s = '%s/dl/%s/%s' % (K, p.get('dl_dir', name), f['source'])
        if os.path.exists(s): shutil.copy(s, d); print('added:', name, f['source'])
        else: print('MISSING:', name, f['source']); missing += 1
print('missing:', missing)
P
cat "$W/sources-report.txt"; ! grep -q ^MISSING "$W/sources-report.txt"
tar cf - -C "$K/out" legal-info/sources legal-info/licenses legal-info/manifest.csv | split_big buildroot-packages.tar
ls -la "$O"
