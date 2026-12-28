#!/bin/sh
# lodcmp.sh <ref> <new>: explicit texture levels (lod_*.frag) on a texture with 7 levels, images have to be identical
cd /mnt/data/edge/tmp; for i in /mnt/data/edge/root/t/fs/lod_*.spv; do i=$(basename $i .spv); T=
for d in $1 $2; do T="$T $(chroot /tmp/edge /usr/bin/env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_ICD_FILENAMES=/root/drv/$d.json /root/t/fs/vkfs_an w=1280 h=720 reps=11 mips=7 frag=/root/t/fs/$i.spv out=/tmp/lodc_$d.raw 2>/dev/null | sed 's/.*med \([0-9.]*\).*/\1/')"; done
cmp -s lodc_$1.raw lodc_$2.raw && R=same || R=DIFFERENT; echo "$i $T ms $R $(md5sum < lodc_$2.raw | cut -c1-6)"; done
