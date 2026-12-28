# Alpha release checklist

Goal: a card image that others can flash, play on and contribute to. Rule: only what is under **Must** stops the release. Everything
else goes to **Known issues** in the release notes. Started 2026-12-28.

## Must

### The image
- [ ] Our own Buildroot image starts on the console, next to Knulli's ready-made system (`/mnt/os/boot/a133.part` is there, never started)
- [ ] Rebuilt with the current Mesa (0041), Linux and sway fixes
- [ ] One file for a whole card: writes with any flasher, fills the card at the first start
- [ ] First start on an empty card, without this console's settings: menu, buttons, sound, Wi-Fi from the menu
- [ ] The internal storage is never written; taking the card out starts stock again
- [ ] Clean shutdown and restart from the menu, without file system errors

### Works for a player
- [x] Volume keys in every program, "Sparta" included (2026-12-28, confirmed by the user)
- [x] Speakers loud enough: at stock's levels (2026-12-28, confirmed by the user). [ ] Headphones: not tried yet
- [ ] One game each starts, plays and quits with the buttons: NES, SNES, Mega Drive, GBA, PS1, N64, PSP, Dreamcast, a port
- [ ] RetroArch's menu (Menu + B) and quit (Menu + Start), confirmed with real presses
- [ ] **Real sleep** (suspend to RAM instead of s2idle; the user wants it in the alpha, 2026-12-28): the power button sleeps and wakes, the
  screen always comes back, Wi-Fi and sound too, and it lasts for days. Needs CPU power-down in TF-A, so it's the biggest item here
- [ ] Battery level is right, and turns off safely when empty
- [ ] Battery life measured by playing from full to empty once: menu, light game, heavy game
- [ ] Battery savings, the easy ones (measured with `os/vab.sh`, see below):
  - [x] The menu stops drawing when nothing moves: by far the biggest one. Linux 0115 (stick jitter) and ES's power saver mode "enhanced"
    (stops after 3 s), set on the console and as the image's default. [ ] Check that clock, battery level and videos still update
  - [ ] Menu and light games don't need 2 GHz: find a CPU limit that costs no frames
  - [x] Fewer I2C transfers per CPU clock change (Linux 0114, register cache for the voltage regulator): 33 -> 4.5 interrupts
  - [ ] Backlight: a lower default
- [ ] Heat: an hour of a heavy game without a crash

### Safe and legal to publish
- [ ] No keys, Wi-Fi data, personal names or addresses in the image, the repo and its history
- [ ] SSH: off by default, or no fixed password that everybody knows
- [ ] No closed driver, no stock files, no games, no BIOS files. "Sparta" is a separate project and isn't included
- [ ] Every firmware file in the image may be passed on (GPU, XR829 Wi-Fi and Bluetooth): source and licence written down
- [ ] Licences and credits: Knulli, Batocera, Buildroot, Mesa, Linux, sway; sources or build steps for everything GPL
- [ ] Our own name: it mustn't look like an official Knulli release

### For contributors
- [ ] README: what it is, how to flash, how to go back to stock, what works
- [ ] Builds from the repo alone on another PC, written steps
- [ ] How to report a bug: one command that collects logs without private data
- [ ] Known issues, and a list of good first tasks
- [ ] Version number in the menu and in the file name

## Good to have (not blocking)
- Kernel, each one kept only if it measures better: `-mcpu=cortex-a53`, multi-generational LRU, unneeded tracing off, CPU idle states. Thin LTO: tried, no clear gain, see below. BORE: its patch is reported not to build
  on 7.3 yet
- GPU clock and voltage scaling (fixed at 702 MHz)
- PPSSPP shown directly; "show FPS" for PPSSPP
- RGB lights, Bluetooth in the menu, evmapy hotkeys

- **Pocket Native** (https://github.com/whovian64/pocket-native, asked for by the user): 3DS games recompiled to native ARM64 instead of
  emulated. Its README lists the TrimUI Smart Pro as played by testers, on TrimUI's own firmware, "OpenGL ES only, and some games may crash". Aim for its **Vulkan** renderer
  on our driver (our OpenGL is Zink on top of Vulkan, so that saves a layer); OpenGL ES is the fallback. To do: start it from Ports, buttons,
  sound, screen rotation, then compare both renderers in one game. It needs the user's own game dumps. MIT, its multiplayer code GPL 3.0 or
  later, its logos aren't free to use

## Later
- Video encoding, upstream submission

## Battery: what costs power

The AXP717 only measures the charging current: `current_now` shows 240 mA whatever the console does. `os/vab.sh` compares the battery's
voltage instead, which drops with the load (four busy cores: -48 mV). Higher is better. 2026-12-28, menu, three rounds:

| | against the menu as it is |
|---|---|
| menu not drawing (process stopped) | +19 mV |
| backlight 666 -> 200 of 1333 | +4 mV |
| CPU limited to 1.2 GHz | +3.5 mV |

The rounds differ by up to 6 mV within one state, so the last two are only a rough hint.

## Gains so far

Idle menu, about 10 s, same kernel version (2026-12-28):

| | before | now |
|---|---|---|
| GPU jobs | 339 | 0 |
| I2C interrupts | 69573 | 11324 |
| battery voltage gained by stopping the menu's process | +19 mV | +0.4 mV |

So an idle menu now costs next to nothing beyond the screen and the rest of the system. "Before" for the first two rows already has ES's
"instant" power saver mode; "enhanced" also gets to 0 GPU jobs. The voltage was measured in turns (3 and 4 rounds), on the LTO kernel for "now". Battery life in hours isn't measured yet.

**zram** (512 MB, lz4, set up in `os/tsp-autostart.sh`): with 593 MB available, 723 MB of extra files in memory fitted, nothing was
killed and the menu kept running. The swap held 320 MB in 193 MB of memory (library code; games' data may compress differently).

### Thin LTO kernel: no clear gain, not used

LTO is about the whole kernel, not about one program. Compared: GCC as before, and clang 19 with thin LTO, `-mcpu=cortex-a53`,
multi-generational LRU and function tracing off, all at once. Same patches in both, CPU at 1608 MHz (`os/kbench.sh`, 5 rounds on one core, median):

| | GCC | clang, LTO | |
|---|---|---|---|
| pipe between two processes | 9.20 us | 8.06 us | 12% faster |
| system call | 0.306 us | 0.334 us | 9% slower |
| fork | 18.5 ms | 18.5 ms | same |
| `perf bench sched messaging`, half length | 2.88 s | 2.88 s | same |
| "Sparta", first fight, one run each | 42.4 fps | 43.2 fps | within what runs may differ |

Starts, Wi-Fi and the menu work with it. Since several things changed at once, tracing off and the LRU are still worth a test with GCC.
