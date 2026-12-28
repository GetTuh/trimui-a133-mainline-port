#!/bin/sh
# blmax.sh <ref> <new> <shader>: largest difference of blended images of two drivers (run in the chroot)
export MESA_SHADER_CACHE_DISABLE=1 PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
R=/tmp/blmax-ref.raw; N=/tmp/blmax-new.raw; cd /root/t
one() { : > $3; VK_ICD_FILENAMES=/root/drv/$1.json timeout 20 ./vkfs frag=fs/$2.spv reps=1 blend=$b mask=$k under=1 $f out=$3 >/dev/null 2>&1; }
for f in "" "fmt=srgb"; do for m in "1 15" "2 15" "3 15" "4 15" "5 15" "6 15" "7 15" "8 15" "0 7" "4 7"; do b=${m% *}; k=${m#* }
one $1 $3 $R; one $2 $3 $N
if [ -s $R ] && [ -s $N ]; then echo "$3 blend=$b mask=$k $f $(cmp -l $R $N | awk 'function o(x,r,i){r=0;for(i=1;i<=length(x);i++)r=r*8+substr(x,i,1);return r}{d=o($2)-o($3);if(d<0)d=-d;h[d]++;n++}END{printf "differing bytes %d:", n+0; for(d in h) printf " by %d: %d", d, h[d]}')"; else echo "MISSING $3 $b $k $f"; fi; done; done
