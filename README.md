# TrimUI Smart Pro: mainline Linux

Mainline Linux, U-Boot and Trusted Firmware for the **TrimUI Smart Pro** handheld (TG5020,
Allwinner **A133 Plus**). No vendor kernel or vendor boot loader: upstream code plus a series of
board and SoC patches, kept small and in upstream style so it can be submitted.

The device: 4x Cortex-A53 at up to 2 GHz, 1 GB RAM, a 720x1280 MIPI DSI panel mounted in
landscape, PowerVR GE8300 GPU, Allwinner Cedar video engine, AXP717 PMIC, XR829 Wi-Fi/Bluetooth,
two analog sticks, RGB LEDs, two USB-C ports.

## Status

Not submitted upstream yet.

| Area | Status |
|---|---|
| Boot | ✅ Mainline U-Boot + TF-A, blob-free boot chain, DRAM at the stock timings |
| Display | ✅ MIPI DSI panel (ER68576, detected by its panel ID; other IDs get the OTM1289A init), backlight, console rotated to landscape |
| GPU | ✅ PowerVR GE8300 at 702 MHz: Vulkan (Mesa, patched), OpenGL 3.2 / OpenGL ES 3.1 through Zink. 99% of the stock driver's really drawn frames in vkmark, faster in some scenes (docs/gpu-driver-progress.md); RetroArch (mgba, gambatte, fceumm) at full rate under the cage compositor in Vulkan and OpenGL mode. PPSSPP's Qt frontend doesn't start (it requires desktop OpenGL 4.6) |
| Video decoding | ✅ H.264 and H.265 (bit-exact, up to 4K), MPEG-2; behind the IOMMU, zero-copy to the display |
| Input | ✅ Buttons and both sticks (two UART microcontrollers) as one gamepad, power and volume keys, slider switch |
| Wi-Fi | ✅ XR829, 2.4 GHz, HT40 + short GI: ~35-39 Mbit/s receive, ~30-32 Mbit/s send (iperf3, 40 MHz AP); stable MAC address. Station, access point (hotspot, `rootfs/root/ap-up.sh`) and station + AP at the same time. WPA2 recommended: WPA3 (SAE) works but is slow (management frame protection in the firmware), see docs/wifi-throughput.md |
| Bluetooth | ✅ XR829 (H4 on UART1): firmware loaded at boot by a userspace uploader, classic and LE scanning work; stable BD address. Works alongside Wi-Fi at normal scan duty cycles (see docs/wifi-bt-coexistence.md) |
| Audio | ✅ Stereo speakers and headphones, jack detection mutes the speakers |
| Power | ✅ Battery level and charging (AXP717): 2.5 A input limit, 1.92 A charge current, battery current reading. No USB-PD or Type-C negotiation: the board has no PD chip and the PMIC's CC pins aren't connected (docs/axp717-typec-bc-re.md). CPU frequency scaling 408-2000 MHz, thermal throttling (CPU trips at 80, 88 and 95 °C, down to 1200, 816 and 408 MHz; GPU at 88 °C, critical at 110 °C), suspend (s2idle) |
| USB | ✅ Data port: OTG by ID pin. Device mode with DMA (NCM network: ~310 Mbit/s to the host, ~155 from it, survives suspend); host mode with 5 V VBUS from the AXP717 (bus-powered hubs, sticks ~33 MB/s, Ethernet adapters), switched by the ID pin; no back-feed into a USB-C charger (docs/usb-otg.md). Second port: host only |
| Other | ✅ SD card, eMMC, RTC, RGB LEDs (23), UART console, reboot, hardware watchdog |
| Not working yet | ❌ video encoding. GPU frequency scaling isn't implemented (the GPU runs at a fixed 702 MHz). VP9 hardware decode is not possible: the A133 has no Hantro G2 (see docs/vp9-bringup.md); VP9 decodes in software. |

Suspend (s2idle) re-tested 2026-11-07 with the GPU, video engine and WiFi active (the xradio and sunxi watchdog suspend patches fixed a resume hang in the XR829 driver and a watchdog reset). Wake by RTC alarm and by the power, volume up and volume down keys is verified. The USB gadget re-enumerates after resume (musb "Preserve the session" patch) and the GPU survives suspend (powervr "system sleep PM ops" patch). On 2026-12-29: 50 of 50 short sleeps in a row and one of 3 h 18 min; the screen used to stay black after waking, fixed by 0117. There is no suspend to RAM yet.

[`docs/gpu-video.md`](docs/gpu-video.md) describes the GPU and video bring-up in detail.

## The games system (alpha in preparation)

On top of this there is a complete system for playing: our own image, built with Buildroot from Knulli's sources (which build on Batocera),
with EmulationStation, RetroArch and PPSSPP on the open graphics driver. It isn't an official Knulli release and isn't released yet.

- The highlights on one page: [`HIGHLIGHTS.md`](HIGHLIGHTS.md)
- What works, how it is built and what was tested: [`docs/os-knulli.md`](docs/os-knulli.md)
- What is still missing before the alpha: [`docs/alpha-checklist.md`](docs/alpha-checklist.md)
- `os/mkcard.sh` makes one file for a whole SD card. The console's internal storage with the stock system isn't written to: without the
  card, the stock system starts as before.

### Flashing it, and going back to stock

There is no download yet; until then the file has to be built with `os/mkcard.sh`. It hasn't been started from a freshly flashed card yet.

1. Use a card without anything you need: **flashing erases all of it**.
2. Write `trimui-smart-pro.img` to the whole card, with balenaEtcher or `dd`. Check twice that you picked the card and not a disk of your PC.
3. Turn the console off, put the card in, turn it on. The first start grows the last partition to the size of the card and copies the Wi-Fi
   firmware from the console's own storage, which it only reads.
4. Connect to Wi-Fi in the menu.
5. Copy games to `userdata/roms/<system>` on the card's last partition (`TSPOS`), and BIOS files to `userdata/bios`. The partition is ext4,
   which Windows can't open without extra software.

**Back to stock:** turn the console off and take the card out. It then starts the stock system from its own storage.

### Reporting a bug

Right after the problem, start **Bug report** from Ports (or run `sh /etc/tsp-report.sh` over SSH). It writes `bug-report-<date>.txt`
into the folder `userdata` of the card's last partition (ext4), so a PC with Linux can read it.

It contains versions, clocks, temperatures, a few settings and the last system messages. Network names, passwords, hardware and network
addresses, serial numbers and the names of your games are masked. It is plain text: please read it before you attach it to an
[issue](https://github.com/GetTuh/trimui-a133-mainline-port/issues), and say what you did, what you expected and what happened.

## Repository layout

```
patches/
  linux/         Kernel series (120 patches) and defconfig
  u-boot/        Board support, DRAM arbiter priorities, Wi-Fi MAC alias (3 patches)
  tf-a/          Watchdog fix for system reset (1 patch)
  mesa/          PowerVR Vulkan driver and Zink fixes (43 patches) and build_mesa.sh
os/              The games system: image recipe (knulli/), our changes to it (layer/), card file, start and test scripts
rootfs/          Files installed on the device
  etc/inittab           busybox init: mounts, watchdog, the scripts below, serial shell
  etc/usb-net.sh        USB network gadget (10.55.0.2) and SSH server at boot
  etc/xr829-firmware.sh copies the Wi-Fi and Bluetooth firmware from the stock system at the first start
  etc/wifi-boot.sh      connects Wi-Fi at boot if /etc/wpa_supplicant/home.conf exists
  etc/audio-defaults.sh quiet mixer levels at boot
  root/wifi-up.sh       connects Wi-Fi with /etc/wpa_supplicant/home.conf
  root/edge-chroot.sh   Alpine edge chroot for the GPU/video userspace (Mesa, GStreamer)
  root/wayland-session.sh  runs a program in a cage Wayland session, landscape
  root/cpuload.sh       CPU load per process over an interval
image/           SD card image: assemble_image.sh, update_sd_kernel.sh, extlinux.conf
tools/           Development tools (see below), tools/gpu/ for GPU and display tests
tests/video/     Decoder test: ve_test.sh compares hardware and software decoding
tests/gpu-matrix/ GPU/display test matrix: RetroArch cores, Wayland/X11 clients, frame rates, underflows
docs/            gpu-video.md, gpu-perf-vs-stock.md (fragment throughput), gpu-v1-transfer.md (transfer
                 path on the v1 parameter format), USB OTG, Wi-Fi, Bluetooth, charging and VP9 notes;
                 history/ for older write-ups
vendor-notes/    Register dumps and notes from the stock firmware, for comparison
```

## Building

The patches apply with `git am` to the commits below; the result is the tree that was tested.
Cross compiler: `aarch64-linux-gnu-`.

### Linux

```sh
git clone --branch v7.3.4 --depth 1 https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git
cd linux
git am /path/to/repo/patches/linux/*.patch
cp /path/to/repo/patches/linux/trimui-a133-smartpro_defconfig arch/arm64/configs/
```

The config builds the GPU firmware into the kernel, from `firmware/` in the kernel tree:
`firmware/powervr/rogue_22.102.54.38_v1.fw` from Imagination's
[linux-firmware fork](https://gitlab.freedesktop.org/imagination/linux-firmware/-/tree/powervr),
branch `powervr`. It may be passed on with its licence, [`licenses/LICENSE.powervr`](licenses/LICENSE.powervr).

The firmware of the Wi-Fi and Bluetooth chip has no licence that allows that, so it isn't included anywhere.
`/etc/xr829-firmware.sh` copies it at the first start from the stock system on the console's internal storage,
which it only reads.

```sh
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- trimui-a133-smartpro_defconfig
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- Image allwinner/sun50i-a133-trimui-smartpro.dtb
```

The GE8300 isn't on the `powervr` driver's list of supported cores yet: boot with
`powervr.exp_hw_support=1` (`image/extlinux.conf` does).

### Trusted Firmware and U-Boot

```sh
git clone https://github.com/ARM-software/arm-trusted-firmware.git
cd arm-trusted-firmware
git checkout 6a164dd
git am /path/to/repo/patches/tf-a/*.patch
make CROSS_COMPILE=aarch64-linux-gnu- PLAT=sun50i_a133 bl31

git clone https://source.denx.de/u-boot/u-boot.git
cd u-boot
git checkout 6073c36b2c8d39afe3ecc789b281667a3ddebc70
git am /path/to/repo/patches/u-boot/*.patch
make trimui-smartpro_defconfig
make CROSS_COMPILE=aarch64-linux-gnu- \
     BL31=/path/to/arm-trusted-firmware/build/sun50i_a133/release/bl31.bin
```

The result is `u-boot-sunxi-with-spl.bin`.

### Mesa (Vulkan driver)

The PowerVR driver is cross-built for Alpine Linux (musl) in an `alpine:edge` container:

```sh
mkdir mesa-build && cd mesa-build
git clone https://gitlab.freedesktop.org/mesa/mesa.git
git -C mesa checkout 01bab9302a6bf0a082c7ba8c49d74427cf10b0cf
git -C mesa am /path/to/repo/patches/mesa/*.patch
cp /path/to/repo/patches/mesa/build_mesa.sh .
docker run --rm -v "$PWD":/work -w /work alpine:edge sh build_mesa.sh
```

The driver ends up in `build/src/imagination/vulkan/libvulkan_powervr_mesa.so`. It replaces the
one of Alpine's `mesa-vulkan-imagination` package in the chroot on the device (see Userspace).

## Installing

`image/assemble_image.sh` builds an SD card image from the U-Boot binary, kernel, device tree and
a root file system: U-Boot at 128 KiB, a 64 MiB FAT32 boot partition with `Image`, the DTB and
`extlinux/extlinux.conf`, then the root partition and optionally a `TRIMUIDATA` partition for the
chroot. The card used during development has U-Boot
at 8 KiB instead; the boot ROM boots from both. With an SD card in the slot, the device boots
from it rather than from the eMMC.

To update an existing card, `image/update_sd_kernel.sh` replaces kernel and DTB on its boot
partition in a card reader, and `tools/push_kernel.sh` installs them on the running device over
USB.

## Userspace

The root file system is a minimal Alpine Linux 3.22 with busybox init, plus the files in
`rootfs/`. The USB-C charging port comes up as a USB network adapter at boot: the device is
`10.55.0.2`, reachable over SSH (dropbear, key login). With a network in
`/etc/wpa_supplicant/home.conf` it also joins Wi-Fi at boot, shows its address on the panel and takes
SSH there.

The GPU and video userspace (current Mesa, GStreamer) runs in an Alpine edge chroot that
`rootfs/root/edge-chroot.sh` creates on an ext4 partition labelled `TRIMUIDATA` on the SD card
and mounts at `/tmp/edge`. Examples:

```sh
# Vulkan, straight to the display
chroot /tmp/edge env PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 vkcube --wsi display

# OpenGL ES through Zink, in a Wayland session in landscape
/root/wayland-session.sh weston-simple-egl -f

# Hardware video decoding, played on the display
chroot /tmp/edge gst-launch-1.0 filesrc location=video.mp4 ! qtdemux ! h264parse \
    ! v4l2slh264dec ! queue ! kmssink driver-name=sun4i-drm plane-id=35 can-scale=true \
      plane-properties="s,zpos=(int)3"
```

Mesa refuses the GE8300 without `PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1`, as it isn't a
conformant Vulkan implementation yet.

## Tools

| Tool | Purpose |
|---|---|
| `tools/push_kernel.sh` | Installs kernel/DTB on the device's SD card over the USB network (UART as fallback) |
| `tools/uboot_test_boot.py` | Boots a test kernel/DTB once from U-Boot over the UART; the next reboot uses the default again |
| `tools/uart_session.py`, `uart_push.py` | Holds the UART console open behind a FIFO; md5-verified transfers over it |
| `tools/reboot_loop.sh` | Reboot reliability test |
| `tools/padview/` | Framebuffer gamepad viewer |
| `tools/rainbow.sh` | Colour cycle on the stick and logo LEDs |
| `tools/devmem.c`, `i2creg.c`, `regsnap.c` | Register access: MMIO, I2C (the PMIC), PMIC and pin controller snapshots |
| `tools/drmtest.c` | DRM modeset test without libdrm |
| `tools/ncm_gadget.sh`, `test_gadget.sh` | USB gadget setups for device-mode tests |
| `tools/backup_restore/` | Backup of the stock system's eMMC and RAM, eMMC restore (scripts only) |
| `tools/gpu/` | GPU and display tests, see [`docs/gpu-video.md`](docs/gpu-video.md) |

## What's not in this repo

No source trees, and nothing copyrighted by the vendor: no firmware blobs, kernel images, eMMC or
RAM dumps, or decompiled vendor code, and not the Allwinner manual. The source trees are almost
entirely unmodified upstream code, for which a patch series is the reviewable form. The vendor's
files aren't ours to redistribute, and dumps of a physical unit contain device-specific data.
`vendor-notes/` has only our own measurements. The vendor files can be pulled from your own
device: `tools/backup_restore/` for the eMMC, the stock firmware for the firmware files.

## History

The display stayed black for a long time. It had several independent causes, all of which had to
be fixed: SRAM C mapped to the CPU (which hides the whole display engine register space), the
display engine clocks missing from the device tree, the TCON interrupt pointing at the DSI's,
the panel reset on the wrong pin and, finally, the wrong panel controller: this unit's panel is an
ER68576, not the OTM1289A named in the vendor device tree.
[`docs/history/community-help-request.md`](docs/history/community-help-request.md) is the
write-up from that time.

## License

The patches are under the license of the project they modify: GPL-2.0 for Linux and U-Boot,
BSD-3-Clause for TF-A, MIT for Mesa. Everything else in this repo is GPL-2.0-or-later
([`LICENSE`](LICENSE)) unless noted otherwise.

The card image contains many more programs, some for **non-commercial use only**: [`docs/licences.md`](docs/licences.md).

## Credits

This builds on the work of the linux-sunxi community, in particular the `sun4i` DRM driver
family, the `sunxi-ng` clock drivers and Cedrus, on Imagination's open-source `powervr` kernel
driver and Mesa PowerVR driver, on fifteenhex's [xradio](https://github.com/fifteenhex/xradio) driver for the XR819 (imported in
`0042` and extended for the XR829), and on Paul Kocialkowski's U-Boot series for the A133 NSI arbiter,
which `patches/u-boot/0003` ports.
