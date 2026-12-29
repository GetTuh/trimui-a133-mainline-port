# Squeezers OS

A games system for the **TrimUI Smart Pro** (TG5020, Allwinner A133 Plus) on current Linux and an open graphics driver. It runs from the SD
card. The stock system on the console's internal storage isn't touched: take the card out and it starts as before.

> **Alpha, not released yet.** It has only ever run on **one console**. It should work on every Smart Pro, but nobody can promise that yet:
> the memory in them can differ. If yours doesn't start, take the card out, nothing is changed. Please tell us either way.

## Why?

- **The open graphics driver keeps up with the closed one:** 99% of stock on average in our benchmark, faster in some scenes
- **Linux 7.3** instead of the stock system's 4.9
- **Fast:** the menu is up about 8 seconds after the kernel starts, NES games about 5.5 seconds after you pick them
- **EmulationStation, RetroArch and PPSSPP** with Vulkan, based on Knulli
- **PortMaster** is there from the start, for native ports of PC games

All of it, with numbers: [`HIGHLIGHTS.md`](HIGHLIGHTS.md)

## What works

| | |
|---|---|
| Checked: start, picture, sound, leaving | NES, Mega Drive, GBA, PSP |
| Started, hardly tested | SNES, PS1, N64, Doom |
| Included, not tested with a game | Game Boy, Master System, Game Gear, 32X, arcade, Dreamcast (needs its BIOS) |
| Console | Buttons, both sticks, sound, headphones, vibration, volume and brightness keys, Wi-Fi, battery level, sleep |
| Not yet | Deep sleep: the console sleeps, but uses more battery than it should. Idle sleep and Bluetooth in the menu |
| Broken for now | The RGB lights around the sticks: they can't be set in the menu |

Known problems and what is planned: [`docs/alpha-checklist.md`](docs/alpha-checklist.md)

## Installing

There is no download yet. Until then you can [build the card file yourself](docs/build.md).

1. Use a card without anything you need: **flashing erases all of it**.
2. Write `squeezers-os-0.1-trimui-smart-pro.img` to the whole card, with balenaEtcher or `dd`. Check twice that you picked the card and not a disk of your PC.
3. Turn the console off, put the card in, turn it on. The first start takes longer: it makes the last partition as big as the card and copies the
   Wi-Fi firmware from the console's own storage, which it only reads.
4. Connect to Wi-Fi in the menu.
5. Copy games to `userdata/roms/<system>` and BIOS files to `userdata/bios` on the card's last partition (`TSPOS`). It is an ext4 partition,
   which Windows can't open without extra software.

**Back to stock:** turn the console off and take the card out.

## Buttons in a game

| Press | What happens |
|---|---|
| Menu, briefly | Short menu: save, load, options, cheats, exit |
| Menu + Start | Leave the game |
| Volume keys | Volume |
| Menu + volume keys | Brightness |
| Power, briefly | Sleep and wake |
| Power, 2 seconds | Turn off |

## Reporting a bug

Right after the problem, start **Bug report** from Ports (or run `sh /etc/tsp-report.sh` over SSH). It writes `bug-report-<date>.txt`
into the folder `userdata` of the card's last partition (ext4), so a PC with Linux can read it.

It contains versions, clocks, temperatures, a few settings and the last system messages. Network names, passwords, hardware and network
addresses, serial numbers and the names of your games are masked. It is plain text: please read it before you attach it to an
[issue](https://github.com/Trimui-Squeezers/trimui-a133-mainline-port/issues), and say what you did, what you expected and what happened.

## Contributing

PRs are welcome, AI-assisted ones too, as long as you tested them on a real console first: [`CONTRIBUTING.md`](CONTRIBUTING.md).

## For developers

| | |
|---|---|
| [`docs/build.md`](docs/build.md) | Build everything with one command |
| [`docs/hardware.md`](docs/hardware.md) | What of the hardware works with mainline Linux, development tools |
| [`docs/gpu-driver-progress.md`](docs/gpu-driver-progress.md) | The graphics driver: what was tried, measured and left to do |
| [`docs/os-knulli.md`](docs/os-knulli.md) | How the games system is put together |
| `patches/` | Our changes to Linux (120), U-Boot (3), Trusted Firmware (1) and Mesa (43; the graphics driver also has [its own repository](https://github.com/Trimui-Squeezers/mesa-powervr)) |
| `os/` | The games system: build scripts, Buildroot board (`knulli/`), our files in it (`layer/`) |
| `rootfs/`, `image/` | The small base system that starts it, and the card's layout |
| `tools/`, `tests/` | Development tools and tests |

No game, BIOS file, closed driver or other file of the maker is in this repository or in the card file.

## Licence

The patches have the licence of the project they change: GPL-2.0 for Linux and U-Boot, BSD-3-Clause for Trusted Firmware, MIT for Mesa.
Everything else here is GPL-2.0-or-later ([`LICENSE`](LICENSE)) unless noted otherwise.

The card file contains many more programs. **It may be passed on for free but not sold**, because some of them are for non-commercial use only:
[`docs/licences.md`](docs/licences.md)

This is an unofficial project. It isn't made or supported by Knulli, Batocera, TrimUI, Allwinner or Imagination.

## Credits

leow149 started the port of Linux, U-Boot and Trusted Firmware to this console, and this project builds on it. The games system is based on
[Knulli](https://knulli.org) and [Batocera](https://batocera.org).

The port builds on the work of the linux-sunxi community, in particular the `sun4i` DRM driver
family, the `sunxi-ng` clock drivers and Cedrus, on Imagination's open-source `powervr` kernel
driver and Mesa PowerVR driver, on fifteenhex's [xradio](https://github.com/fifteenhex/xradio) driver for the XR819 (imported in
`0042` and extended for the XR829), and on Paul Kocialkowski's U-Boot series for the A133 NSI arbiter,
which `patches/u-boot/0003` ports.
