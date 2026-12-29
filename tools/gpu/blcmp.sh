#!/bin/sh
# blcmp.sh <ref> <new>: compares blended images of two drivers (run in the chroot)
export MESA_SHADER_CACHE_DISABLE=${NC-1} PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
O=/tmp/blcmp; mkdir -p $O; cd /root/t
one() { # ref new shader
for f in "" "fmt=srgb"; do for m in "1 15" "2 15" "3 15" "4 15" "5 15" "6 15" "7 15" "8 15" "0 7" "4 7"; do
b=${m% *}; k=${m#* }; n=$3-$b-$k-$f
for d in $1 $2; do rm -f $O/$d-$n.raw; VK_ICD_FILENAMES=/root/drv/$d.json timeout 20 ./vkfs frag=fs/$3.spv reps=1 blend=$b mask=$k under=1 $f out=$O/$d-$n.raw >/dev/null 2>&1 || echo "FAIL rc $d $n"; done
if [ ! -s $O/$1-$n.raw ] || [ ! -s $O/$2-$n.raw ]; then echo "MISSING $n"; elif cmp -s $O/$1-$n.raw $O/$2-$n.raw; then echo same; else echo "DIFF $n $(cmp -l $O/$1-$n.raw $O/$2-$n.raw | wc -l) bytes"; fi
rm -f $O/$1-$n.raw $O/$2-$n.raw; done; done; }
for s in tex1 texalpha minmax; do one $1 $2 $s > $O/$s.log & done; wait
cat $O/*.log | sort | uniq -c; rm -f $O/*.log
