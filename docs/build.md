# Building the card image

One script builds everything from this repository and public downloads: kernel, boot loader, graphics driver, the games system and the
finished card file. It also collects the source code that has to be published next to a release.

## What you need

- A Linux PC (x86-64) with `podman`, `git`, `curl` and `python3`. Compilers aren't needed, they run in containers
- About 150 GB of free space and 16 GB of memory or more
- Time: the first build compiles more than 500 packages, which takes hours

## Everything at once

```sh
git clone -b gpu-driver-speed https://github.com/Trimui-Squeezers/trimui-a133-mainline-port
sh trimui-a133-mainline-port/os/release.sh work
```

The result is in `work/release`:

| File | What it is |
|---|---|
| `trimui-smart-pro.img` | The card file. How to flash it: [README](../README.md) |
| `sources/` | The source code of everything in it. Files over 2 GB are split, join them with `cat name.part* > name` |
| `SHA256SUMS` | Checksums of both |
| `alpine-installed` | The packages of the base system with their versions |

To use the PC for something else meanwhile, limit the load: `P=2 J=4 sh .../os/release.sh work` builds two packages at a time with four jobs each.

## Step by step

`release.sh work <step>...` runs single steps, for example after an error or a change:

| Step | What it does | Result in `work/` |
|---|---|---|
| `containers` | Makes the container with the compilers (`os/Containerfile`) | |
| `kernel` | Linux 7.3.4 with `patches/linux`, and the graphics chip's firmware, checked by checksum | `linux/arch/arm64/boot/Image` |
| `boot` | Trusted Firmware, U-Boot, and the uploader for the Bluetooth firmware | `u-boot/u-boot-sunxi-with-spl.bin`, `xr829_bt_up` |
| `mesa` | Gets Mesa and applies `patches/mesa`; it is compiled in the next step | `mesa/` |
| `knulli` | Knulli's sources with our board and patches (`os/knulli`), built with Buildroot | `knulli/out/images/rootfs.squashfs`, log in `knulli.log` |
| `sources` | Collects the source code | `release/sources` |
| `card` | Puts the card file together (`os/mkcard.sh`) and adds the base system's sources | `release/` |

- A source tree is only fetched and patched once. To start one over, for example after changing its patches, delete its folder:
  `work/linux`, `work/tf-a`, `work/u-boot`, `work/mesa` or `work/knulli/src`.
- After changing one package of the games system, this is much faster than a new build:
  `sh os/knulli/build.sh work/knulli/src work/mesa rebuild <package>`
- How the games system is put together, and what was found on the way: [`os-knulli.md`](os-knulli.md).

## Trying a build without flashing

Copy `rootfs.squashfs` to the card's last partition (`TSPOS`) as `boot/<name>`, write `<name>` into the file `system` there and restart. If the
menu ends three times in a row, the console renames `system` to `system.failed` and goes back to the image `boot/knulli`, if there is one.

`image/update_sd_kernel.sh` replaces kernel and device tree on a card in a card reader.
