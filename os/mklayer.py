#!/usr/bin/env python3
"""mklayer.py <ubuntu arm64 root> <mesa DESTDIR> <libSDL2 file> <layer source> <output dir> <es_input.cfg of Knulli>

Puts together the directory that is mounted on top of Knulli's system:
Mesa and SDL2 instead of the closed driver's versions, sway in /opt/tsp and this repository's scripts.
"""
import os, re, shutil, stat, subprocess, sys

root, mesa, sdl, src, out, es_input = sys.argv[1:]
libdir = f"{root}/usr/lib/aarch64-linux-gnu"
# Part of Knulli's system, or replaced by our Mesa
SYSTEM = re.compile(r"^(ld-linux|libc\.so|libm\.so|libdl\.|librt\.|libpthread\.|libresolv\.|libstdc\+\+|libgcc_s|libudev\.|"
                    r"libEGL|libGLES|libgbm|libGL)")
# Used by Mesa and SDL2 in every program
SHARED = ["libdrm.so.2", "libwayland-client.so.0", "libwayland-server.so.0", "libwayland-cursor.so.0",
          "libwayland-egl.so.1", "libxkbcommon.so.0",
          "libvulkan.so.1"]  # Knulli's Vulkan loader has no Wayland support

def needed(f):
    t = subprocess.run(["readelf", "-d", f], capture_output=True, text=True).stdout
    return re.findall(r"NEEDED.*\[(.*)\]", t)

def closure(files):
    todo, seen = list(files), {}
    while todo:
        for n in needed(todo.pop()):
            if n in seen or SYSTEM.match(n):
                continue
            p = f"{libdir}/{n}"
            if not os.path.exists(p):
                sys.exit(f"missing {n}")
            seen[n] = p
            todo.append(p)
    return seen

def put(a, b, mode=0o755):
    os.makedirs(os.path.dirname(b), exist_ok=True)
    shutil.copyfile(os.path.realpath(a), b)
    os.chmod(b, mode)

os.makedirs(out, exist_ok=False)
shutil.copytree(src, out, dirs_exist_ok=True)

for n in SHARED:
    put(f"{libdir}/{n}", f"{out}/usr/lib/{n}")
for n, p in closure([f"{libdir}/{n}" for n in SHARED]).items():
    if n not in SHARED:
        put(p, f"{out}/usr/lib/{n}")

progs = ["sway", "swaymsg", "swaybg", "wlr-randr", "grim"]
for n, p in closure([f"{root}/usr/bin/{x}" for x in progs]).items():
    if n not in SHARED:
        put(p, f"{out}/opt/tsp/lib/{n}")
for x in progs:
    put(f"{root}/usr/bin/{x}", f"{out}/opt/tsp/libexec/{x}")
    w = f"{out}/opt/tsp/bin/{x}"
    os.makedirs(os.path.dirname(w), exist_ok=True)
    # Not LD_LIBRARY_PATH: the programs that sway starts would inherit it
    open(w, "w").write("#!/bin/sh\nexec /lib/ld-linux-aarch64.so.1 --library-path /opt/tsp/lib "
                       f"--argv0 {x} /opt/tsp/libexec/{x} \"$@\"\n")
    os.chmod(w, 0o755)

# sway with patches/sway, built by build-sway.sh: without it, rotated full-screen programs are upside down in screenshots and overlays
if os.environ.get("SWAY"):
    put(os.environ["SWAY"], f"{out}/opt/tsp/libexec/sway")
else:
    print("warning: SWAY isn't set, using Ubuntu's sway without the rotation fix")

for d, _, files in os.walk(f"{mesa}/usr/lib"):
    for f in files:
        if ".so" in f:
            p = f"{d}/{f}"
            q = f"{out}/usr/lib/{os.path.relpath(p, mesa + '/usr/lib')}"
            os.makedirs(os.path.dirname(q), exist_ok=True)
            if os.path.islink(p):
                os.symlink(os.readlink(p), q)
            else:
                shutil.copy(p, q)
# Names the programs were linked with
for link, target in (("libGLES_CM.so", "libGLESv1_CM.so.1"), ("libGLES_CM.so.1", "libGLESv1_CM.so.1"),
                     ("libGLESv1_CM.so", "libGLESv1_CM.so.1"), ("libEGL.so", "libEGL.so.1"),
                     ("libGLESv2.so", "libGLESv2.so.2")):
    p = f"{out}/usr/lib/{link}"
    if not os.path.lexists(p):
        os.symlink(target, p)
put(sdl, f"{out}/usr/lib/libSDL2-2.0.so.0.3200.8")
# Keyboard maps for sway and SDL2
shutil.copytree(f"{root}/usr/share/X11/xkb", f"{out}/usr/share/X11/xkb", symlinks=True, dirs_exist_ok=True)
icd = f"{out}/usr/share/vulkan/icd.d"
os.makedirs(icd, exist_ok=True)
for f in os.listdir(f"{mesa}/usr/share/vulkan/icd.d"):
    t = open(f"{mesa}/usr/share/vulkan/icd.d/{f}").read()
    open(f"{icd}/powervr_mesa_icd.json", "w").write(t)
# Hide the closed driver's entry (overlayfs whiteouts need root: an empty manifest is skipped by the loader)
shutil.copy(f"{icd}/powervr_mesa_icd.json", f"{icd}/mali_icd.json")
# Buttons for EmulationStation and the emulators' settings
t = open(es_input, encoding="utf-8").read()
if "TrimUI Smart Pro Gamepad" not in t:
    entry = open(f"{os.path.dirname(os.path.abspath(__file__))}/es_input_entry.xml", encoding="utf-8").read()
    if t.count("</inputList>") != 1:
        sys.exit(f"{es_input}: expected one </inputList>")
    t = t.replace("</inputList>", entry.rstrip("\n") + "\n</inputList>")
p = f"{out}/usr/share/emulationstation/es_input.cfg"
os.makedirs(os.path.dirname(p), exist_ok=True)
open(p, "w", encoding="utf-8").write(t)
print("layer:", subprocess.run(["du", "-sh", out], capture_output=True, text=True).stdout.split()[0])
