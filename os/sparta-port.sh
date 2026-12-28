#!/bin/bash
# God of War: Ghost of Sparta (native port). The game's folder is on the card outside of this system: /mnt/os/sparta.
G=/opt/sparta
mkdir -p $G
mountpoint -q $G || mount --bind /proc/1/root/mnt/os/sparta $G || exit 1
cd $G || exit 1
export LD_LIBRARY_PATH=$G/lib-tsp SPARTA_DATA_DIR=$G/data SDL_VIDEO_DRIVER=wayland
export SPARTA_RENDER_THREAD=1 SPARTA_CATCH_UP=1 SPARTA_SUBMIT_THREAD=1 SPARTA_PARALLEL_LISTS=1
# What is in the game's menu isn't set here, as that would lock it there. Only first defaults, for settings not saved yet:
[ -e data/settings.ini ] && for s in video.internal_scale=1 video.half_rate=0 video.frame_skip=0; do
	grep -q "^${s%%=*}=" data/settings.ini || echo "$s" >> data/settings.ini
done
exec ./Sparta.new --play > $G/play.log 2>&1
