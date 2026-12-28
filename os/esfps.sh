#!/bin/sh
# esfps.sh <env...>: restart EmulationStation with extra environment, measure frames/s and GPU time per frame
T=/sys/kernel/tracing; R=/mnt/os/root
for p in $(pidof emulationstation); do kill $p; done; i=0; while ps w | grep -q "[s]way -c" && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
cd /; setsid sh /root/knulli-es.sh env "$@" emulationstation --no-splash > /tmp/es.log 2>&1 < /dev/null &
sleep 24; echo 4096 > $T/buffer_size_kb; echo > $T/trace
for e in gpu_scheduler/drm_sched_job_run gpu_scheduler/drm_sched_job_done drm/drm_vblank_event_delivered; do echo 1 > $T/events/$e/enable; done
sleep 4; for e in gpu_scheduler drm; do echo 0 > $T/events/$e/enable; done
cp $T/trace $R/tmp/tr.txt
chroot $R /usr/bin/python3 - "$*" <<"P"
import re,sys
run={};own={};last=0;busy={};n={};f=0
cl={}
for l in open("/tmp/tr.txt"):
    if l[0]=="#": continue
    m=re.search(r"\s(\d+\.\d+): (\w+): ",l)
    if not m: continue
    t=float(m[1])
    if m[2]=="drm_vblank_event_delivered": f+=1; continue
    k=re.search(r"fence=(\d+):(\d+)",l); k=(k[1],k[2])
    if m[2]=="drm_sched_job_run": run[k]=t; own[k]=re.search(r"client_id:(\d+)",l)[1]
    elif k in run:
        s=max(run[k],last); c=own[k]; busy[c]=busy.get(c,0)+max(0,t-s); n[c]=n.get(c,0)+1; last=max(last,t)
print(sys.argv[1] or "default","| frames/s %.1f"%(f/4),"| GPU busy ms/s per client:",{c:round(b*250) for c,b in busy.items()})
P
