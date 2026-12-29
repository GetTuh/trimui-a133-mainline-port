#!/bin/sh
# pmcmp.sh <ref driver> <new driver>: images and times of an indexed mesh with small triangles,
# with and without blending (run in the chroot, needs vkfs as /root/t/vkfsm, mesh.vert and m_*.frag in /root/t/mesh)
export MESA_SHADER_CACHE_DISABLE=${NC-1} PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
W=/tmp/pm; rm -rf $W; mkdir -p $W; cd /root/t/mesh || exit 1
for f in m_*.frag.spv; do for b in 0 3; do
	x=$W/$f-$b
	for d in $1 $2; do
		VK_ICD_FILENAMES=/root/drv/$d.json ../vkfsm vert=mesh.vert.spv frag=$f mesh=60x90 blend=$b under=1 \
			reps=15 out=$x.$d 2>/dev/null | grep -o "med [0-9.]*" > $x.$d.t
	done
	if [ ! -s $x.$1 ] || [ ! -s $x.$2 ]; then r=MISSING
	elif cmp -s $x.$1 $x.$2; then r=identical; else r="DIFFERENT, $(cmp -l $x.$1 $x.$2 | wc -l) bytes"; fi
	echo "$f blend=$b: $(cat $x.$1.t) -> $(cat $x.$2.t) ms, $r"
done; done
rm -rf $W
