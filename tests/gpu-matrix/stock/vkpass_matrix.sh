cd /tmp/gpubench
r() { ./vkpass reps=40 "$@" 2>&1 || echo "FAIL $? $*"; }
for i in 1 2 3; do echo "# round $i util $(grep -m1 'GPU Util' /sys/kernel/debug/pvr/status) temp $(cat /sys/class/thermal/thermal_zone2/temp)"
r draws=0 src=none shader=flat
r draws=0 src=none shader=flat load=dontcare
r src=none shader=flat
r src=none shader=flat draws=2
r src=none shader=flat draws=4
r src=none shader=flat draws=8
r shader=tex
r shader=tex src=optimal
r shader=tex rt=optimal src=optimal
r shader=tex rot=1
r shader=tex blend=1
r shader=tex blend=1 under=1
r shader=tex blend=1 under=1 rot=1
r src=none shader=flat w=360 h=640
r src=none shader=flat w=720 h=640
r src=none shader=flat w=720 h=320
done
