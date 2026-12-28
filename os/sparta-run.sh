#!/bin/sh
# sparta-run.sh <tag> <binary> [seconds] [VAR=VALUE...]: the recomp's scripted first fight in sway, log in /mnt/os/sparta/run-<tag>.log
# Same settings and input script as build/portmaster/serve/m.sh of the recomp, without its pass tracing.
tag=$1; bin=$2; secs=${3:-60}; shift 3 2>/dev/null || shift $#
R=/mnt/os/root; D=$R/opt/sparta
sh /root/tsp-knulli.sh start >/dev/null || exit 1
touch /tmp/es-hold; trap 'rm -f /tmp/es-hold' EXIT
for p in $(pidof emulationstation Sparta); do kill $p; done
i=0; while ps w | grep -q "[s]way -c" && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
mkdir -p $D /mnt/os/sparta/data-bench; mountpoint -q $D || mount --bind /mnt/os/sparta $D
S="900:pad a;1140:pad a;1200:pad a;1380:pad start"; f=1440; while [ $f -le 4380 ]; do S="$S;$f:pad a"; f=$((f+60)); done
cat > $D/start.sh <<X
#!/bin/sh
cd /opt/sparta
export LD_LIBRARY_PATH=/opt/sparta/lib-tsp SPARTA_DATA_DIR=/opt/sparta/data-bench SDL_VIDEO_DRIVER=wayland
export SPARTA_RENDER_THREAD=1 SPARTA_CATCH_UP=1 SPARTA_HALF_RATE=0 SPARTA_SUBMIT_THREAD=1 SPARTA_PARALLEL_LISTS=1 SPARTA_INTERNAL_SCALE=1
export SPARTA_MOVIE_SKIP=1 SPARTA_PERF=${SPARTA_PERF_VIEW:-overlay+log} SPARTA_FRAME_SKIP=0
[ "\$1" = --install ] || export SPARTA_INPUT_SCRIPT="$S"
exec ./$bin "\$@"
X
chmod 755 $D/start.sh
if [ -e /mnt/os/sparta/data-bench/EBOOT.ELF ]; then set -- "$@" /opt/sparta/start.sh --play; else exec chroot $R /opt/sparta/start.sh --install /opt/sparta/sparta.iso --in-place; fi
cd /; setsid sh /root/knulli-es.sh env "$@" > /mnt/os/sparta/run-$tag.log 2>&1 < /dev/null &
# In the last seconds: GPU time per program and CPU time per thread
T=/sys/kernel/tracing; [ -e $T/trace ] || mount -t tracefs t $T
sleep "$((secs - 8))"; echo 4096 > $T/buffer_size_kb; echo > $T/trace
P=$(pidof $bin | cut -d" " -f1); thr() { for t in /proc/$P/task/*; do echo "$(sed 's/.*(\(.*\)).*/\1/; s/ /_/g' $t/stat) ${t##*/} $(sed 's/.*) //' $t/stat | cut -d" " -f12,13)"; done; }
for e in drm_sched_job_run drm_sched_job_done; do echo 1 > $T/events/gpu_scheduler/$e/enable; done
thr > /tmp/thr0; sleep 5; thr > /tmp/thr1
for e in drm_sched_job_run drm_sched_job_done; do echo 0 > $T/events/gpu_scheduler/$e/enable; done
cp $T/trace $R/tmp/tr.txt
{ chroot $R /usr/bin/python3 - <<"Y"
import re
run={};own={};last=0;busy={};n={};first=None
for l in open("/tmp/tr.txt"):
    m=re.search(r"\s(\d+\.\d+): (\w+): .*?fence=(\d+:\d+)",l)
    if not m: continue
    t=float(m[1]); k=m[3]; first=first or t; end=t
    if m[2]=="drm_sched_job_run": run[k]=t; own[k]=re.search(r"client_id:(\d+)",l)[1]
    elif k in run:
        s=max(run[k],last); c=own[k]; busy[c]=busy.get(c,0)+max(0,t-s); n[c]=n.get(c,0)+1; last=max(last,t)
d=end-first
print("GPU busy %, jobs/s per program:",{c:(round(100*b/d),round(n[c]/d)) for c,b in busy.items()})
Y
echo "CPU % per thread:" $(awk 'NR==FNR{a[$2]=$3+$4;next}{d=($3+$4-a[$2])/5;if(d>=3)printf "%s:%d ",$1,d}' /tmp/thr0 /tmp/thr1); } > /mnt/os/sparta/sum-$tag.txt
awk '/^\[perf\] fps/{for(i=1;i<=NF;i++){if($i=="fps")f=$(i+1);if($i=="rthread")r=$(i+1);if($i=="copies")c=$(i+1);if($i=="cpu"){m=$(i+1);h=$(i+3)}}; k++; F[k]=f;R[k]=r;C[k]=c;M[k]=m;H[k]=h} END{for(i=k-19;i<=k;i++){a+=F[i];b+=R[i];g+=C[i];p+=M[i];q+=H[i]}; printf "last 20 s: %.1f fps, render thread %.1f ms, copies %.1f, cpu %d MHz, %.0f C\n",a/20,b/20,g/20,p/20,q/20}' /mnt/os/sparta/run-$tag.log >> /mnt/os/sparta/sum-$tag.txt
cat /mnt/os/sparta/sum-$tag.txt
cat /sys/class/thermal/thermal_zone0/temp /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq
for p in $(pidof $bin); do kill $p; done; sleep 2; for p in $(pidof $bin); do kill -9 $p; done
