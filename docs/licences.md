# Licences and credits of the card image

**The image may be passed on for free, but not sold.** The emulators for SNES (snes9x), Mega Drive (Genesis Plus GX) and arcade (FBNeo)
and the menu themes allow non-commercial use only. PicoDrive (32X) has a licence of that kind too (the old MAME one).

It is an unofficial build. It isn't made or supported by Knulli, Batocera, TrimUI, Allwinner or Imagination.

## What it is made of

| Part | From | Licence |
|---|---|---|
| System, menu settings, game launcher | [Knulli](https://github.com/knulli-cfw), which builds on [Batocera](https://github.com/batocera-linux/batocera.linux), built with [Buildroot](https://buildroot.org) | GPL-2.0-or-later (Buildroot), each package its own |
| Menu | EmulationStation, Batocera's and Knulli's version | MIT |
| Emulators | [RetroArch](https://www.retroarch.com) and libretro cores, [PPSSPP](https://www.ppsspp.org) | GPL; the cores named above are non-commercial |
| Our theme (Squeezers) | Drawings and layout: this project. Console logos: Art Book Next (Anthony Caccese), after Dan Patrick. Font: Fira Sans | MIT; CC BY-NC-SA 2.0; OFL 1.1 |
| Squeezers Anthem (first menu song) | GetTuh | All rights with GetTuh, included here with permission |
| Themes | Art Book Next (Anthony Caccese), es-theme-knulli (symbuzzer) | CC BY-NC-SA 2.0; GPL-3.0 with logos under CC BY-NC-SA 4.0 (CkauNui) |
| Graphics driver | [Mesa](https://mesa3d.org), PowerVR driver by Imagination, our patches in `patches/mesa` | MIT |
| Compositor | [sway](https://swaywm.org) and wlroots | MIT |
| Kernel | [Linux](https://kernel.org), the port by leow149, our patches in `patches/linux` | GPL-2.0 |
| Start-up | [U-Boot](https://u-boot.org), [Trusted Firmware](https://www.trustedfirmware.org) | GPL-2.0, BSD-3-Clause |
| Base system | [Alpine Linux](https://alpinelinux.org) | each package its own |
| GPU firmware | Imagination | may be passed on with [`licenses/LICENSE.powervr`](../licenses/LICENSE.powervr) |

Every package of the image with version, licence and source: [`licenses/packages.csv`](../licenses/packages.csv), made by Buildroot
(`make legal-info`, 2026-12-29). "unknown" there means that the recipe doesn't name a licence, not that there is none. Fourteen packages
whose licence file doesn't match the recipe's checksum were added by hand.

## Not in the image

- The Wi-Fi and Bluetooth firmware (no licence to pass it on): copied from the console's own stock system at the first start.
- Five small programs that Knulli's sources only contain compiled, without a source or licence we could find (`batteryplus`, `fb-flush`,
  `ff-rumble`, `gpu-boost`, `idlewatcher`). `os/knulli/.../tsp-rumble.c` replaces the one we need.
- Knulli's frames around the games ([knulli-bezels](https://github.com/chrizzo-hb/knulli-bezels), by chrizzo-hb and mugwomp93): no licence.
- BIOS files and commercial games. Knulli's demo games are removed as well.

## Source code

The GPL asks whoever passes on programs to offer their source code as well. `os/release.sh` collects it in `release/sources`, and **these
files are published together with the card file of the same build**:

| File | Contents |
|---|---|
| `linux.tar.xz`, `u-boot.tar.xz`, `tf-a.tar.xz`, `mesa.tar.xz` | With our patches applied |
| `buildroot-packages.tar` (in parts) | All packages of the games system as downloaded, the patches of the recipes, and their licence texts |
| `knulli-buildroot.tar.xz` | The recipes and build scripts, with our board |
| `alpine-packages.tar` | Recipes and sources of the base system's packages |
| `this-repository.tar.xz` | This repository |

[`build.md`](build.md) describes how to build the card file from them.
