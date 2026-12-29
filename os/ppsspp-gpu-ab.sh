# ppab.sh: PPSSPP in the saved scene with the old and the new driver in turns: GPU busy % over 6 s, PPSSPP's own counter in the pictures /tmp/pp<tag>*.raw
exec > /tmp/ppab.log 2>&1; R=/mnt/os/root; T=/sys/kernel/tracing; [ -e $T/trace ] || mount -t tracefs t $T; mkdir -p $R/opt/tst
for d in old new; do cp /mnt/os/drv-$d.so $R/opt/tst/$d.so; echo "{\"ICD\":{\"api_version\":\"1.4.366\",\"library_arch\":\"64\",\"library_path\":\"/opt/tst/$d.so\"},\"file_format_version\":\"1.0.1\"}" > $R/opt/tst/$d.json; done
trap 'rm -rf $R/opt/tst; echo END' EXIT
for d in old new old new; do n=$((n+1)); i=0; while [ $(cat /sys/class/thermal/thermal_zone0/temp) -gt 58000 ] && [ $i -lt 24 ]; do sleep 5; i=$((i+1)); done
( sleep 24; echo 4096 > $T/buffer_size_kb; echo > $T/trace; for e in run done; do echo 1 > $T/events/gpu_scheduler/drm_sched_job_$e/enable; done; sleep 6; for e in run done; do echo 0 > $T/events/gpu_scheduler/drm_sched_job_$e/enable; done; cp $T/trace $R/tmp/pp$n.txt ) &
sh /root/ppt.sh /usr/bin/PPSSPP "3 (VULKAN)" $d$n VK_DRIVER_FILES=/opt/tst/$d.json; wait
chroot $R /usr/bin/python3 - $n $d <<"Y"
import re,sys
run={};last=0;b={};n={};first=None;end=0
own={}
for l in open("/tmp/pp%s.txt"%sys.argv[1]):
    m=re.search(r"\s(\d+\.\d+): (\w+): .*?fence=(\d+:\d+)",l)
    if not m: continue
    t=float(m[1]);k=m[3];first=first or t;end=t
    if m[2]=="drm_sched_job_run": run[k]=t;own[k]=re.search(r"client_id:(\d+)",l)[1]
    elif k in run:
        c=own[k];b[c]=b.get(c,0)+max(0,t-max(run[k],last));n[c]=n.get(c,0)+1;last=max(last,t)
d=end-first
print("GPU",sys.argv[2],{c:"%.1f%% busy, %.0f jobs/s, %.2f ms/job"%(100*x/d,n[c]/d,1000*x/n[c]) for c,x in b.items()})
Y
rm -f $R/tmp/pp$n.txt; done
