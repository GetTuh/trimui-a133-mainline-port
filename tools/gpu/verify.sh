#!/bin/sh
# verify.sh <ref> <new>: correctness suite and images of both drivers, independent parts at the same time
# (so the mesh times are only a rough guide). Results: /tmp/verify.log
L=/tmp/verify.d; mkdir -p $L; rm -f $L/*.log /tmp/verify.log
J=/root/drv/$2.json; E=/mnt/data/edge
echo "{\"ICD\":{\"api_version\":\"1.4.363\",\"library_arch\":\"64\",\"library_path\":\"/root/drv/$2.so\"},\"file_format_version\":\"1.0.1\"}" > $E$J
[ -s $E$J ] && [ -s $E/root/drv/$2.so ] || { echo "driver $2 not installed" > /tmp/verify.log; exit 1; }
chroot /tmp/edge /usr/bin/env VK_ICD_FILENAMES=$J sh /root/t/check.sh > $L/1check.log 2>&1 &
chroot /tmp/edge sh /root/t/pmcmp.sh $1 $2 > $L/2mesh.log 2>&1 &
chroot /tmp/edge sh /root/t/blcmp.sh $1 $2 > $L/3blend.log 2>&1 &
sh /root/cmpfs.sh $1 $2 > $L/4images.log 2>&1 &
wait
{ for f in $L/*.log; do echo "== $f"; cat $f; done; dmesg | grep -iE "powervr|gpu" | tail -4; echo VERIFY DONE; } > /tmp/verify.log
