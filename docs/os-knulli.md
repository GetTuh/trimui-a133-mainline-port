# OS: Knulli on the mainline kernel

Goal: a Buildroot system with EmulationStation like Knulli's, on this repository's boot chain, kernel and open GPU driver.
Status 2026-12-28: only Knulli's sources were read, nothing is built or tested.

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
| `trimui_inputd` (S12) | Not needed: the kernel has one gamepad device |
| `setalpha` (S13) | Not needed: a workaround for the stock display driver |
| `insmod xradio_*_tsp.ko` (S03, pm/sleep.d) | Driver of the kernel, no unloading for suspend |
| `brightness` (closed tool) | `/sys/class/backlight` |
| `knulli-rumble`: `/sys/class/gpio/gpio227` | GPIO numbers differ, to be checked |
| `cputemp`, `gputemp`: thermal zones 0 and 1 | Check the order of the zones |
| `knulli-resolution`: `fbset` | Ask the compositor or DRM |
| `rtk_hciattach` for Bluetooth | The uploader of this repository |
| USB modes: `adb`, others in S28usbmode | configfs gadget, NCM works |

## To check

- [ ] EmulationStation and SDL2 need a display path: Knulli draws through the closed driver straight to the framebuffer. Here
      either SDL's KMS/DRM or Wayland, and the panel is portrait, so something has to rotate the picture.
- [ ] Knulli patches RetroArch, PPSSPP and SDL2 for the closed driver. They may be wrong or useless with Mesa.
- [ ] Toolchain headers: Knulli builds against 4.9 headers.
- [ ] Prebuilt programs in the overlay that link against the closed driver (`ppsspp_libretro.so`, flycast's SDL2).
- [ ] Space for a full build: the PC had 28 GB free.
