# OS: Knulli on the mainline kernel

Goal: a Buildroot system with EmulationStation like Knulli's, on this repository's boot chain, kernel and open GPU driver.
Status 2026-12-28: EmulationStation and Doom (RetroArch, prboom) run on Linux 7.3.4 and the open driver, with sound and
buttons, in sway from Knulli's own chroot. Menu scrolling 59 fps, Doom 59 fps with 77% idle CPU. The console
boots straight into the menu (`os/tsp-autostart.sh`).

## How the test system is built

Knulli's system is one squashfs file. It stays unmodified; a directory with our files is mounted on top (overlayfs).

- Card: partition 4 (LABEL=TSPOS, from sector 16777216) with `boot/knulli`, `layer/`, `upper/`, `userdata/`.
- `os/mklayer.py`: puts the layer together: Mesa (Vulkan, Zink for EGL and OpenGL ES) and SDL2 2.32.8 (Wayland) built against
  Ubuntu 24.04's arm64 packages (glibc 2.39, Knulli has 2.40), sway 1.9 in `/opt/tsp`, scripts from `os/layer`.
- `os/tsp-knulli.sh`: runs it in a chroot of the running system. Knulli's init scripts don't run there.
- **Never run `S02resize`, `S11share` or `knulli-part` unchanged:** they choose disks by partition number, and resize or format.
- Kernel options needed: squashfs with zstd, overlayfs, uinput, uhid, hidraw, joydev, exFAT, NTFS, zram.
- Mesa: build `src/git_sha1.h` first (`ninja src/git_sha1.h`), a file that needs it can be compiled too early. EGL's `.pc` file
  (libegl-dev) has to be there for SDL2, or it silently leaves out Wayland. mesa needs the `wayland-scanner` of the same version
  as the libraries.

## Sources

- https://github.com/knulli-cfw/knulli-linux (read at 57afa66, 2026-10-01): a Buildroot external tree with two submodules,
  `batocera` (batocera.linux at 487014d) for most packages and `buildroot` (knulli-cfw/buildroot at c2d7985).
- Newest Smart Pro image: `knulli-a133-trimui-smart-pro-scarab-20260511.img.gz` (1.9 GB).
- Keep the licence notices of everything that is copied.

## What Knulli's Smart Pro board uses (configs/knulli-a133.board, board/allwinner/a133)

| Knulli | Here |
|---|---|
| Kernel 4.9.191, prebuilt `uImage` and modules | Linux 7.3.4 with `patches/linux` |
| Prebuilt `boot0`, `boot_package.fex`, `BR2_PACKAGE_UBOOT_A133` | U-Boot and TF-A from this repository |
| `BR2_PACKAGE_POWERVR_GE8300_DRIVER`, `mali_icd.json`, SDL2 patch for the closed driver | Mesa: Vulkan, and OpenGL ES through Zink |
| `trimui_inputd` (S12) | Not needed: the kernel has one gamepad device (L2 and R2 were missing, Linux 0108) |
| `setalpha` (S13) | Not needed: a workaround for the stock display driver |
| `insmod xradio_*_tsp.ko` (S03, pm/sleep.d) | Driver of the kernel, no unloading for suspend |
| `brightness` (closed tool) | `/sys/class/backlight` |
| `knulli-rumble`: `/sys/class/gpio/gpio227` | Kernel patch 0110: `gpio-vibrator` on PH3; own `knulli-rumble` in the layer. Confirmed on the console |
| `cputemp`, `gputemp`: thermal zones 0 and 1 | Check the order of the zones |
| `knulli-resolution`: `fbset` | Ask the compositor or DRM |
| `rtk_hciattach` for Bluetooth | The uploader of this repository |
| USB modes: `adb`, others in S28usbmode | configfs gadget, NCM works |

## Found while starting it

- Knulli's Vulkan loader has no Wayland support: Zink then crashes in `zink_kopper_displaytarget_create` when a window is
  created. The layer replaces `libvulkan.so.1`.
- SDL2 needs `/usr/share/X11/xkb`, which Knulli doesn't have ("Failed to create XKB context").
- sway: `gbm_create_device failed`. It allocates buffers on the display controller, which can't render. Mesa needs a software
  driver (`-Dgallium-drivers=zink,softpipe`) for that; being built.
- sway counts `transform` in the other direction than `wlr-randr`: 270, not 90.
- Buttons: SDL2 ignores gamepads while its window has no keyboard focus, and there is no keyboard. Knulli's
  `sdl2_disable_joystickShouldIgnoreEvent.patch` removes that. Knulli's programs also need functions its patches add
  (`SDL_JoystickDevicePathById`; without it EmulationStation crashes on the first button). Build with `os/build-sdl2.sh`.
- The patched SDL2 only finds gamepads through udev. `knulli-es.sh` starts udevd and triggers only input and sound. Rules that
  mount disks or touch the network are masked in `os/layer/etc/udev/rules.d`.
- SDL2 needs `SDL_OPENGL=OFF`, otherwise RetroArch stops with "Could not initialize OpenGL / GLES library".
- Loopback has to be up (EmulationStation's local interface on port 1234, RetroArch commands). Launch a game from a shell:
  `curl -X POST -d /userdata/roms/prboom/doom1_shareware.wad http://127.0.0.1:1234/launch`
- `S12populateshare` creates the folders in `/userdata`; it is safe (copies only). Without `system/logs` no game starts.
- Sound: PipeWire with a fixed sink for `hw:0,0` (`os/layer/etc/pipewire`).
- The menu ran at 20 to 30 fps at first: see Mesa 0031 and 0032 in `gpu-driver-progress.md`. Measure with `os/esfps.sh`.
- **Black screen after some restarts: fixed by Linux 0111.** The panel ID read failed (`panel ID read 0xda failed (-5)`) and the panel
  stayed dark while sway drew 59 fps with the backlight on. The restart was only a reset of the SoC, which leaves the panel powered, and
  the panel is then reset a second time without a power cycle. Turning off and on brought it back. Now the restart goes through
  the AXP717 (register 0x27 bit 1: all rails off and on). Same kernel, 2026-12-28: after the old kind of restart the ID read failed,
  after the next one through the AXP717 the panel answered. 0109 (assume the ER68576) doesn't help in that case.
  Screenshots don't show this problem: they are taken before the display controller. Check `dmesg | grep "panel ID"`.
  Still possible after a reset by the watchdog.
- [ ] **Sleep:** 2026-12-28, power pressed, pressed again: screen black, backlight on (kernel with 0111, panel fine before).
  2026-12-29, black screen after waking: found and fixed (0117). It wasn't the sleep: every second time the screen was switched on failed,
  after plain blanking too (24 of 24 alternated). The user confirmed three times that "panel ID read failed" after waking means a black
  screen and an answer means a picture, so this can be tested without anybody looking. Resetting the panel when it doesn't answer (even
  6 times) and switching the D-PHY off completely didn't help. Holding it in reset while it is off, instead of sending display off and
  sleep in, does: 12 of 12 (6 sleeps, 6 blankings). Then 50 of 50 light sleeps in a row (5 s each,
  woken by the RTC): the panel answered, Wi-Fi, menu and sound server were back each time. Still to do: somebody looks at the screen after a sleep with this kernel.
  Suspend to RAM, stage 1 (2026-12-29, built, not tested on the console yet; not in patches/ until it is): SYSTEM_SUSPEND in TF-A. Linux
  switches off the other three cores, the last one waits in EL3 for an interrupt and goes on at the warm boot entry point (returning from
  the power down hook panics on a Cortex-A53). DRAM, PLLs and rails stay on. Next stages: DRAM self-refresh, which has to run from SRAM
  because BL31 itself is in DRAM here, then PLLs and rails. A bad BL31 can keep the console from starting: only try it with somebody there.
  Sleep is only s2idle so far. For later: real suspend to RAM, and cut the panel's power while asleep so that it starts clean.
- Buttons in RetroArch (Knulli's defaults): Menu + B menu, Menu + Start quit, Menu + Y save, Menu + X load. Presses written to the
  gamepad's event device can't test combinations: the driver keeps reporting the real state and releases them.
- Start at boot: `/etc/inittab` has `::once:/etc/tsp-autostart.sh`. It starts the menu again if it stops (gives up after 3 times
  within 20 s each), sets the saved volume, and restarts or turns off when EmulationStation asks for it. An empty file `noknulli`
  on the card's FAT partition turns it off. SSH doesn't depend on it. Tests that need the screen: `touch /tmp/es-hold`.
  Tested: boot, crash of EmulationStation, `knulli-shutdown -r` and `-s`.
- Volume keys, brightness (Menu + volume), the power button (short: suspend, long: turn off) and screenshots are Knulli's own
  scripts, started by its `thd` (triggerhappy). `shutdown`, `halt` and `reboot` are replaced in the layer: they leave a note for
  `tsp-autostart.sh`, outside of the chroot. Knulli's Wi-Fi/USB suspend hook is switched off, mainline doesn't need it.
  Suspend and wake by alarm tested with the menu running (16 s, picture, sound server and Wi-Fi come back).

## The Buildroot board (os/knulli)

`a133-mainline`: Knulli's A133 target with an option `BR2_PACKAGE_KNULLI_A133_MAINLINE` that replaces the closed driver by our Mesa
(`package/gpu/mesa-powervr`) and adds sway and SDL2's Wayland and KMS drivers. Same versions of glibc (2.40) and SDL2 (2.32.8) as
Knulli's image. Knulli's own A133 patches are left out: all four are for the closed driver or the 4.9 kernel.

    git clone https://github.com/knulli-cfw/knulli-linux src; cd src; git checkout 57afa66; git submodule update --init --depth 1
    podman build -t localhost/knulli-build -f Dockerfile scripts; cd ..
    sh os/knulli/setup.sh src
    sh os/knulli/build.sh src <mesa with patches/mesa> defconfig
    sh os/knulli/build.sh src <mesa with patches/mesa>          # 4 packages at a time, 6 jobs each: P=, J=

- The kernel is built separately, only its headers (6.12) are used. The result, `out/images/rootfs.squashfs`, is meant to replace
  Knulli's `boot/knulli` on the TSPOS partition: no new flashing of the card.
- It starts with a small set (524 packages: menu, RetroArch, 12 cores, PPSSPP). The end of the board file turns the rest off.
- `setup.sh` also copies `os/layer` and the gamepad entry into the board, so both variants use the same scripts. Knulli's scripts that
  resize, format or pick partitions by number (`S02resize`, `S11share`, `knulli-part`, `knulli-usbmount`) do nothing in this board.
- Installing: copy `rootfs.squashfs` to the TSPOS partition as `boot/<name>` and write `<name>` into the file `system` there. It gets its
  own `upper-<name>` for changes; `userdata` (games, settings, saves) is shared. Without the file `system`, the ready-made image is used.
  If the menu ends 3 times in a row, `tsp-autostart.sh` renames `system` to `system.failed`, keeps the log in `es-failed.log` and
  reboots into the ready-made image. Tested with a broken image. It doesn't notice a system that hangs: delete `system` over SSH.
- After changing a package: `sh os/knulli/build.sh src <mesa> rebuild <package>...`. A plain Buildroot rebuild leaves old copies in the image,
  because every package keeps its own copy of what it depends on (found with `mesa-powervr`: new driver built, old one in the image).
- **First start of our own image (2026-12-28)**, menu 13 s after the kernel starts. What was missing:
  - sway had no access to the screen: `BR2_PACKAGE_SEATD_BUILTIN` (board file).
  - No game started: EmulationStation's `gamesdb.xml` says `id` now, Knulli's launcher looked for `name` (`patches/0004`).
  - RetroArch crashed with its `gl` driver: no EGL attributes for OpenGL ES 2 in a build with ES 3 (`package/retroarch/retroarch/040`).
  - After an error box in the menu, `os/emutest.sh` can't start more games: restart the menu first.
- **Restarts and turning off** left the card's file systems unclean every time ("recovery complete" at each start): init's `umount -a` runs
  while the menu, sound and swap still use them. `rootfs/etc/tsp-stop.sh` (inittab `::shutdown:`) ends those first. Clean since then.

## One file for a whole card (os/mkcard.sh)

    sh os/mkcard.sh rootfs.squashfs Image sun50i-a133-trimui-smartpro.dtb u-boot-sunxi-with-spl.bin xr829_bt_up out

- Boot partition, base system (Alpine 3.22 with `rootfs/`) and TSPOS with our image. Built from this repo and those files, never from a used
  card, so no settings, networks or keys of a console get in.
- `os/tsp-grow.sh` lets the last partition fill the card before it is mounted. Tested on a disk image: partition and file system grow, the
  data stays the same, a second run does nothing, a mounted partition is left alone. Not tested on a real empty card yet.
- Wi-Fi in the menu: Knulli's `knulli-wifi` needs connman, which doesn't run here. Ours (`os/layer/usr/bin/knulli-wifi`) passes everything
  to `/etc/tsp-wifi.sh` in the base system, which uses wpa_supplicant and the menu's settings. `home.conf` still goes first if it exists.

- Menu icons (2026-12-28): aeroplane mode uses our `knulli-planemode` (Knulli's asks connman). The USB network device is called `gadget0`,
  because the menu counts every `usb0` address as "connected". In the power saver mode "enhanced" the clock, battery and network icons stood
  still until a button was pressed; now the menu draws one frame per minute (`tsp-power-saver-clock.patch`).

- Scripted button tests: a virtual gamepad (python-evdev, uinput) with the real one's name takes its place while the driver is unbound. Writing to
  the real event device doesn't work for held buttons, because the driver reports them released 20 ms later.
- New games copied over the network need `/reloadgames` before `/launch` finds them.

## To check

- [x] Restart. [ ] Turn off from the menu and with the power button. [ ] Suspend with the power button while a game runs.
- [x] `mklayer.py` adds `es_input_entry.xml` to Knulli's `es_input.cfg` (a layer built with it isn't installed yet).

- [x] Sound, volume and brightness. [x] A game in RetroArch (Doom).
- [x] Cores with the games Knulli ships (`os/emutest.sh`), launched from the menu, all at full speed, 69 to 75% idle CPU: Mega Drive
  (genesisplusgx), SNES (snes9x), GBA (mgba), PC Engine (pce_fast), C64 (vice, 50 Hz).
- [ ] Heavier ones: N64, Dreamcast, PSP, Saturn, DS (need games). [ ] Hotkeys in games. [ ] Leaving a game with the buttons.
- [ ] Knulli's animated menu options: ES menu 43 fps while opening, not looked at.

- [ ] EmulationStation and SDL2 need a display path: Knulli draws through the closed driver straight to the framebuffer. Here
      either SDL's KMS/DRM or Wayland, and the panel is portrait, so something has to rotate the picture.
- [ ] Knulli patches RetroArch, PPSSPP and SDL2 for the closed driver. They may be wrong or useless with Mesa.
- [ ] Toolchain headers: Knulli builds against 4.9 headers.
- [ ] Prebuilt programs in the overlay that link against the closed driver (`ppsspp_libretro.so`, flycast's SDL2).
- [ ] L2 and R2 with real button presses.
- [ ] A full build: the PC has about 20 GB free and four cores at 1.1 GHz, a kernel alone takes over an hour.

## PPSSPP: 38% speed with OpenGL, 92-102% with Vulkan (2026-12-28)

"God of War: Ghost of Sparta" in the first fight, same save state and settings (1x, automatic frame skip up to 2), one run each,
three readings of PPSSPP's own counter 3 s apart (the scene moves on, so they don't show exactly the same moment):

| | speed | drawn frames/s | busiest threads |
|---|---|---|---|
| Knulli's PPSSPP 1.19.3, OpenGL through Zink | 51, 38, 38% | 10, 8, 8 | GL driver 66%, emulation 43% |
| our Buildroot's PPSSPP 1.19.3, Vulkan | 100, 102, 92% | 20, 21, 19 | emulation 94% |

- Knulli's build only knows Vulkan on a bare display (`VK_KHR_display`), not in a compositor. It crashes at the start ("terminate called
  without an active exception"), leaves `FailedGraphicsBackends.txt`, and the next start uses OpenGL. Our build has `USE_WAYLAND_WSI=ON`
  because the image is configured with `BR2_PACKAGE_BATOCERA_WAYLAND`. Only the program was replaced (Knulli's: `boot-backup/PPSSPP-knulli`).
- With Vulkan the emulation thread is the limit: 43% recompiled game code, 39% PPSSPP, 16% libc (memcpy, mostly from the display list
  loop). The driver is below 1% of it.
- Test: `os/ppsspp-test.sh`. **PPSSPP's folders are fixed in Knulli's patch, `XDG_CONFIG_HOME` doesn't move them**, so the script puts
  copies over them in its own mount namespace.
- [x] sway didn't show it directly, which cost a copy per frame: a bug in wlroots 0.18, fixed 2026-12-29 (`docs/gpu-driver-progress.md`,
  "The compositor's copy again").
- [ ] Knulli's "show FPS" option writes `ShowFPSCounter`, which 1.19 doesn't read: it's `iShowStatusFlags` in `[Graphics]` (6 = both).

**After changing Mesa, build with `build.sh <checkout> <mesa> rebuild mesa-powervr`.** Buildroot doesn't see changed sources of a local tree: a plain build
succeeds with the old driver (happened 2026-12-29). Compare the `.text` sections to check; dates and checksums change when files are stripped.

## Sound: quiet, and volume keys that ran away (2026-12-28)

- **Everything was about 45 dB too quiet.** Knulli's start runs ALSA's generic defaults: about -20 dB for the DAC, -24 dB for the headphone stage that also feeds the
  speakers. Stock has 0 dB. Now `trimui-volume-attenuate auto` sets the levels when the menu starts.
- Knulli's script of that name uses stock's register values (0 is the loudest). Our driver counts the other way: speaker 7, headphones 4 (-18 dB).
- **Volume keys:** Knulli's `volume-button` creates its "held" file itself, sometimes after a short press is already over, then it doesn't stop.
  In "Sparta" one tap went from 100 to 75%. Now it asks the kernel for the key's state (`evtest --query`) and runs with a higher priority.
