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
  - [ ] The menu stops drawing when nothing moves: by far the biggest one
  - [ ] Menu and light games don't need 2 GHz: find a CPU limit that costs no frames
  - [ ] Fewer I2C transfers per CPU clock change (register cache for the voltage regulator, patch written, not tested)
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
- Kernel, each one kept only if it measures better: thin LTO, `-mcpu=cortex-a53`, multi-generational LRU, zram as swap (1 GB of memory, there is
  none now), unneeded tracing off, CPU idle states. BORE: its patch is reported not to build on 7.3 yet
- GPU clock and voltage scaling (fixed at 702 MHz)
- PPSSPP shown directly; "show FPS" for PPSSPP
- RGB lights, Bluetooth in the menu, evmapy hotkeys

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
