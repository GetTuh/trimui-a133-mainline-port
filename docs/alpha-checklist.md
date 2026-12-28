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
- [ ] The power button never leaves a black screen that needs a reset. If sleep can't be fixed in time: screen off only
- [ ] Battery level is right, and turns off safely when empty
- [ ] Battery life measured: menu, light game, heavy game (table below)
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
- Kernel: thin LTO, idle states, fewer I2C interrupts per clock change, smaller configuration
- GPU clock and voltage scaling (fixed at 702 MHz)
- PPSSPP shown directly; "show FPS" for PPSSPP
- RGB lights, Bluetooth in the menu, evmapy hotkeys

## Later
- Real sleep (suspend to RAM), video encoding, upstream submission

## Battery (console's own gauge, screen at the usual brightness, Wi-Fi on)

| | before | after |
|---|---|---|
