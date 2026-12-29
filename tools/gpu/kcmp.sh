# kcmp.sh <ref> <new>: all blend modes with alpha not written, max difference per image (in the chroot)
S="${S:-tex1}"; F="${F:-fmt=unorm}"; B="${B:-0 1 2 3 4 5 6 7 8}"; export MESA_SHADER_CACHE_DISABLE=1 PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1; O=/tmp/kcmp.$$; mkdir -p $O; trap "rm -rf $O" EXIT; cd /root/t
for s in $S; do for f in $F; do for b in $B; do for d in $1 $2; do
VK_ICD_FILENAMES=/root/drv/$d.json timeout 20 ./vkfs frag=fs/$s.spv reps=9 blend=$b mask=${M:-7} under=1 $f out=$O/$d.raw 2>&1 | grep -o "med [0-9.]*" > $O/$d.t; done
echo "$s blend=$b $f: ref $(cat $O/$1.t) new $(cat $O/$2.t) | $(./rawdiff $O/$1.raw $O/$2.raw)"
done; done; done; echo END
