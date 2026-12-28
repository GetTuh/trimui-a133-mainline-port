#!/bin/sh
# At most one CPU clock change per 10 ms (default: 1 ms). Every change also sets
# the regulator over I2C, and light GPU load caused 500 of them per second. That
# made the GPU 2-3% slower (vkmark clear 987 -> 1015, cube 820 -> 833 fps).
# The CPU clock itself makes no difference there.
f=/sys/devices/system/cpu/cpufreq/schedutil/rate_limit_us
[ -w "$f" ] && echo 10000 > "$f"
exit 0
