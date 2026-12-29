# Alpha release milestones

Goal: a card image that others can flash, play on and contribute to. Started 2026-12-28.

## Rules

1. Only one milestone is open at a time. Finish its "Done when" line before opening the next.
2. A new idea goes to **Parking lot**, not into the open milestone.
3. A bug stops the open milestone only if it breaks its "Done when" line. Otherwise it goes to **Known issues**.

**Now: testing (QA) before the alpha** (the user, 2026-12-29). No new features: only bugs, licences, build steps and texts. New ideas go to the
Parking lot. Memory timing for other consoles isn't tried before the alpha: there is only one console here, so the README says that it has only
run on one.

## Waiting for the user

- M4: be there when the new boot firmware (sleep stage 1) is tried for the first time: if it doesn't start, the card has to go into a PC
- M4: sleep and wake with the power button a few more times (picture back once after 3 h 18 min of sleep, confirmed by the user 2026-12-29)
- M3: one run on battery from full until it turns itself off (just leave it on; the log is written by itself)
- M3: a Dreamcast game (and its BIOS), an N64 and a PS1 game, played for a few minutes
- M2: a blank card flashed with the file (no spare card at the moment)

## M1: Our own image starts

- [x] Rebuilt with the current Mesa (0041), Linux (0115) and sway (1.10, doesn't need our fix)
- [x] Our own Buildroot image starts on the console, next to Knulli's ready-made system (2026-12-28: menu 13 s after the kernel starts, picture
  and sound server fine)
- [x] One image that has all fixes (libseat, game launcher, RetroArch): starts with a fresh writable layer; NES, Mega Drive and PSP start on it
- [x] Clean restart from the menu's own route: 5 of 5 on that image, no file system errors
- [x] Clean shutdown from the menu (once, by the user, 2026-12-28): no file system errors at the next start, 0 sectors written to the internal
  storage. The user: "everything seems to function perfectly"
- [x] The internal storage is never written (0 sectors after each of the 5 restarts)
- [x] A broken image falls back to Knulli's system by itself (happened twice: menu didn't start, image file cut off)

**Done when:** it starts, shuts down and restarts 5 times in a row.

## M2: Anyone can flash it

- [x] Every firmware file in the image may be passed on. GPU: yes, licence included. XR829 Wi-Fi and Bluetooth: no licence, so it isn't in the
  image; the console copies it from its own stock system at the first start, read only (tested: Wi-Fi and Bluetooth work, 0 sectors written).
  Firmware for other devices (554 MB) is left out
- [x] No closed driver, no stock files, no games, no BIOS files (the file was searched, also for private data: only public author addresses and test keys). "Sparta" is a separate project and isn't included
- [x] SSH: keys only, and the image has none, so nobody can log in until the owner adds one
- [x] One file for a whole card (1.6 GB, `os/mkcard.sh`), fills the card at the first start
- [x] Wi-Fi from the menu: list, connect, wrong key reported, off (2026-12-28, called the way the menu does it)
- [x] First start without this console's settings (2026-12-28). The console started the base system out of the file itself: last partition grown,
  firmware copied, menu after 22 s, reacts to a scripted button, sound output ready, Wi-Fi connected, 0 sectors written to the internal storage
- [ ] The same from a real card: the only part not tested is U-Boot and the partition table of the file, and real buttons and sound

**Done when:** a blank card, flashed from that one file, reaches the menu with buttons, sound and Wi-Fi working.

## M3: Everything plays

- [x] Volume keys in every program, "Sparta" included (2026-12-28, confirmed by the user)
- [x] Speakers loud enough: at stock's levels (2026-12-28, confirmed by the user)
- [x] Headphones work (2026-12-29, by hand by the user), and again with stock's level, 18 dB below the speaker's
- [ ] One game each starts, plays and quits with the buttons. "Scripted" below: started, right picture, sound output running, Menu + Start ends it
  (2026-12-28, with a virtual gamepad that has the same name as the real one). Still to do for all: play for a while by hand
  - [x] scripted: NES, SNES, Mega Drive, GBA, PSP, a port ("Sparta")
  - [x] scripted: PS1 (free 240p Test Suite, without a BIOS)
  - [x] scripted: N64 (two small free demos). Didn't start before: Knulli's default core isn't in our image. A game built with the new
    libdragon toolkit stays black, because the emulator core doesn't know its boot code
  - Ports had no quit hotkey at all (the first scripted check was wrong); added for every port (`ports.keys`), 3 of 3 with "Sparta". Not in the
    image `a133-m3` yet, only on the console
  - [x] all of the above again on the finished image (`a133-m3`, fresh writable layer), 2026-12-28
  - [ ] Dreamcast: the emulator starts now (same wrong default core before), but the free game needs a real BIOS. Needs a game from the user
- [x] RetroArch's menu (Menu + B) and quit (Menu + Start), scripted. [ ] By hand
- [x] The menu shows the battery level (reported by the user as missing; it didn't know the name `axp20x-battery`). [x] It updates while running (once a minute)
- [x] Turns off safely when empty (`tsp-battery.sh`): message and vibration at 10% and 5%, at 2% or 3.3 V the game is ended and the console turned
  off. Tested with a fake battery during a game
- [ ] Battery level is right: needs one run from full to empty

- [x] Newest image `a133-m4` (Mesa 0042, Linux 0118, power modes, bug report, licences), fresh writable layer, 2026-12-29: NES, Mega Drive, GBA, PSP
  and "Sparta" start, right picture, sound output running, back to the menu. Card file made from it, not started from a real card yet

- [x] Newest image `a133-m5` (Mesa 0043, compositor and menu patches, faster starts), fresh writable layer, 2026-12-29: the same five start with the
  right picture and sound output running, and return to the menu; Menu + Start ends a NES game. Card file made from it, not started from a real card yet
- [x] Newest image `a133-m9` (Linux 0120 with the start-up freeze fixed, faster boot, own version number, kept shaders, quick menu, faster game starts),
  fresh writable layer, 2026-12-29: the same five start with the right picture and sound output running and return to the menu, the right game
  starts after two requests at once, a short press of Menu opens the quick menu 20 of 20 times. Card file made from it, not started from a real
  card yet

**Done when:** every box above is ticked on the M2 image, not on the Knulli system.

## M4: Real sleep

Testing doesn't need anybody at the console: its clock can wake it. Only hangs do. TF-A can switch off single cores here but has no suspend
for this chip, so that has to be written.

The biggest and riskiest item, so it gets its own milestone.

- [ ] CPU power-down in TF-A (first stage written and built 2026-12-29, not tested)
- [ ] Suspend to RAM instead of s2idle: the power button sleeps and wakes (the user wants it in the alpha, 2026-12-28)
- [ ] The screen always comes back (light sleep: 50 of 50 on 2026-12-29 by the panel's answer, the user still has to look; repeat with suspend to RAM)
- [ ] Wi-Fi and sound come back too
- [ ] It lasts for days

**Done when:** 50 sleep and wake cycles without a failure, and one long sleep of at least 2 days.

## M5: Battery and heat

- [x] The menu stops drawing when nothing moves: by far the biggest one (idle GPU jobs 339 -> 0)
- [x] Fewer I2C transfers per CPU clock change (register cache for the voltage regulator; I2C interrupts down 84%)
- [x] CPU limits per game (2026-12-29). "Sparta", title scene, over 6 minutes per run, **fan on**: 1608 MHz 42.5 fps at 79-81 C, 2000 MHz
  42.6 fps at 83-86 C, 1608 MHz again 42.6 fps at 79-80 C. So its launcher now sets 1608 MHz. PPSSPP needs 2000 MHz: at 1608 the saved scene
  makes 16% fewer GPU jobs per second (1410 instead of 1622-1750), so there is no limit for everything
- [x] The menu's "power saver" mode did nothing (it needs a governor our kernel doesn't have). Now a limit of 1200 MHz
  (`knulli-power-mode`), can be chosen per system and game. In the image since `a133-m4`
- [x] "Power saver" is the default for light systems (2026-12-29): NES, Game Boy (Color), Master System, Game Gear, SG-1000, Mega Drive, Doom, from
  12 s after the start on. A mode chosen in the menu is kept. The CPU stays 4.5 C cooler (57.7 -> 53.2 C after 3 minutes, fan on, SNES test
  game). SNES, GBA, 32X, Mega CD and arcade keep 2000 MHz because of their heaviest games. NES, SNES, GBA, Mega Drive and Doom (one free game each, 2026-12-29) keep 58-60 frames/s
  at 2000, 1200 and even 816 MHz (`os/light-games-cap.sh`). At 816 MHz Doom's busiest thread needs 51% of a core. Without a limit the CPU averages
  1100-1900 MHz. (Repeated: in the first run a scripted button press had started another game, so the results were listed under the wrong names.) Still to do: what it saves (only on battery), and heavier games (SNES with extra chips)
- [ ] Thermal limits: adding 2 GHz (0107) had moved them up by three speeds by accident, found 2026-12-29 (87-90 C with the fan off). Fixed in 0118
  (installed 2026-12-29), to be tested without a fan
- [ ] Backlight: a lower default
- [ ] Heat: an hour of a heavy game without a crash, without the fan
- [ ] Battery life measured by playing from full to empty once: menu, light game, heavy game. Last, so it measures the final settings

**Done when:** the three battery life figures are written down for the README.

## M6: Publish

- [ ] Our own name: it mustn't look like an official Knulli release
- [x] Version number in the menu and in bug reports (`board/.../version`, now "0.1" and the build date; it used to show Knulli's name)
- [x] Release version 0.1, and the same in the file name (2026-12-29)
- [x] No keys, Wi-Fi data, personal names or addresses in the image, the repo and its history (2026-12-29: 173 commits searched for the
  network, key, serial number, card ids, mail address and tokens: nothing; the image is checked at every build)
- [ ] Licences and credits (list and page written 2026-12-29: `docs/licences.md`, `licenses/packages.csv`). The licence texts are in the card file. Still open:
  publish the source archives with the release (5.4 GB, made 2026-12-29, 0 missing). The game frames (`knulli-bezels`, no licence) are left out
- [ ] Builds from the repo alone (2026-12-29: `os/release.sh` made the whole card file and all source archives from a fresh clone, 16:54. It had
  to be resumed once: Mesa needed a newer `wayland-protocols`, fixed. Still to do: one run from start to end without a stop, and test the result)
- [x] How to report a bug: one command that collects logs without private data (2026-12-29: `os/tsp-report.sh`, "Bug report" in Ports, README.
  All 30 private words of the user's console planted in a text: none got through. In the image since `a133-m4`)
- [x] README: what it is, how to flash, how to go back to stock, what works, bug reports (2026-12-29; add the download link with the release)
- [ ] Adding games from Windows: they are on an ext4 partition, which Windows can't open, and SSH has no key by default. Options: a separate
  exFAT partition for games, or a network share with a password. To decide with the user
- [x] Known issues, and a list of good first tasks (2026-12-29, below; keep them current)

**Done when:** the final file passes the M2 and M3 checks again on a blank card. Then release.

## Known issues

- **May not start on other consoles** (accepted for the alpha, said in the README)**:** our boot loader uses the memory delays read from one Smart Pro (`TPR11 0x211b151e`, `TPR12 0x14141312`).
  They differ from console to console, and the stock boot loader measures them. [ZyperOS](https://github.com/tarikbc/ZyperOS) (GPL) has U-Boot
  patches that do the same (`board/smartpro/u-boot/patches/0002` and `0003`). Found 2026-12-29 while reading its source, not tried here
- The menu's setting to sleep when nobody uses the console does nothing: Knulli's program for it has no published source, so it was left out
- Sleep is light sleep only (s2idle), so the battery keeps draining faster than in stock's sleep
- Heavy games get hot without a fan (87-90 C seen before the thermal fix 0118) and then slow down
- PS1, N64 and Dreamcast: only tried with free test programs, or not at all (Dreamcast needs a BIOS).
- N64 games built with the new libdragon toolkit stay black
- The battery percentage hasn't been checked over a full discharge
- The image may be given away but not sold: some emulators and themes are non-commercial (`docs/licences.md`)
- If the speaker **and** the headphone output are switched off in the mixer, the sound converter stops, and the menu hangs at the next start of
  a game, waiting for its sound thread (2026-12-29). Nothing in the system does this; to mute, use volume 0, or switch off only `Speaker`
- To check: do video previews play in the power saver mode "enhanced"?
- Seen twice in about 70 starts, before the next fix: a start through the web interface took over 12 s. Not reproduced since, the cause isn't proven
- Fixed 2026-12-29 (found by the user): **volume keys, Menu + volume and the power button did nothing** in our own image. It had Knulli's general
  button file instead of the Smart Pro's (`multimedia_keys.conf`). With it, headphones also get stock's lower level. The earlier checks were
  made on Knulli's ready-made system, which has the right one
- Fixed 2026-12-29: **the console could freeze while starting** (seen once in about 90 boots, text on the screen, only holding the power button
  helped). The serial port of a gamepad half stayed in its speed setting mode, and its interrupt kept a core busy forever (Linux 0119). Restarting the
  ports in a loop froze within 1 to 65 rounds before, 0 times in 200 now. If a start ever hangs for another reason, the watchdog now restarts
  the console after 30 to 50 s (Linux 0120 and `extlinux.conf`; tried once)
- Fixed 2026-12-29: two start requests in a row through the web interface: the second game started by itself later, and every request after that
  started the game before it (starting with the buttons wasn't affected). The menu also no longer goes to sleep in the middle of an animation
- Fixed 2026-12-29: in PPSSPP every combination with Menu (brightness, save state) opened the pause menu as well
- Fixed 2026-12-28: GBA games asked about a BIOS they don't need; remote commands and messages waited until a button was pressed

- [x] "Wi-Fi configuration error" when connecting from the menu, found by the user 2026-12-29: the new connection wasn't started while the old one
  was still ending. Reproduced on the console with the old script (no connection after 45 s); with the new one 3 of 3 connected
- [ ] **Open: Wi-Fi drops** ("Connection to AP lost", again and again within minutes, once with "missed interrupt" before it). Cause unknown
- PortMaster is installed by itself at the first start (`tsp-portmaster`): the script ran on the console in 4.5 s, PortMaster opens and updated
  itself (2026-12-29). The port RVGL was downloaded and starts, with the controller. Not tested yet: the first start of a fresh card
- [x] Our own theme (`es-theme-squeezers`, 2026-12-29), looks like a row of cards on a dark background; the menu calls itself Squeezers OS
- New ports were missing from the menu when PortMaster had updated itself in the same session (it replaces its own running script, which then stops
  before it refreshes the list; found by the user 2026-12-29). `tsp_portmaster_hooks.sh` refreshes it now (tested: PortMaster killed on purpose, the new entry was there)

## Good first tasks

- Play games of systems not listed above and report what works
- Compare the battery percentage with the time left over a whole discharge
- Try other SD cards, headphones, USB devices and Bluetooth controllers
- `tools/gpu/kcmp.sh`: blend modes that are still slow (see "Left" in `gpu-driver-progress.md`)

## Dismissed

- Test that stock still starts without the card (2026-12-28, the user: not needed)

## Parking lot

Not before the alpha is out.

- **First thing after the alpha: upgrade everything to the latest versions** (Linux 7.4 or newer, Mesa, Buildroot/Knulli, emulators). The alpha
  stays on what is tested now (the user, 2026-12-28)
- Kernel, each one kept only if it measures better:
  - thin LTO (2026-12-28: mixed, pipe +12%, syscalls -9%, fight 43.2 vs 42.4 fps from one run each)
  - `-mcpu=cortex-a53`
  - multi-generational LRU (the kernel was built with it once, but never measured with it on)
  - [x] function tracing off (2026-12-29): kept, see "Gains so far"
  - CPU idle states: no driver is active, they need support in Trusted Firmware first
  - BORE: its patch is reported not to build on 7.3, so try it with the upgrade to 7.4
- [x] zram as swap, 512 MB, lz4 (was already done when this list was made)
- GPU clock and voltage scaling (fixed at 702 MHz)
- **Our own quick menu in games** (asked for by the user, 2026-12-28)
  - [x] First version (2026-12-29): a short press of Menu alone opens and closes RetroArch's quick menu, cut down to resume, restart, close, states,
    options, controls, cheats and shaders. "Advanced" is one step back (B): RetroArch's main menu. In PPSSPP it opens the pause menu (states,
    settings). Menu + another button, or Menu held for longer than 0.6 s, doesn't open it. `tsp-menukey.c`, no CPU use while waiting.
    Tested: `tests/menukey_test.py` 10 of 10, PPSSPP 20 of 20 presses, RetroArch open and close
  - [x] By hand, by the user (2026-12-29): works, but no visible way out. It was called "Close Content", now "Exit Game" (RetroArch patch 0001)
  - [ ] An "Advanced" entry in the menu itself needs a change in RetroArch. Ports have their own menus
- [x] PPSSPP shown directly (2026-12-29, all programs)
- [x] "Show framerate" for PPSSPP, and its rewind (2026-12-29: Knulli wrote option names PPSSPP doesn't know any more)
- [x] The menu's web interface started a game once for every system it is listed in, so Doom started twice (fixed 2026-12-29)
- **RGB lights are broken** (reported by the user 2026-12-29): the kernel has all 23, the menu's settings do nothing yet
- Bluetooth in the menu, evmapy hotkeys
- **Pocket Native** (https://github.com/whovian64/pocket-native, asked for by the user): 3DS games recompiled to native ARM64 instead of
  emulated. Its README lists the TrimUI Smart Pro as played by testers, on TrimUI's own firmware, "OpenGL ES only, and some games may crash". Aim for its **Vulkan** renderer
  on our driver (our OpenGL is Zink on top of Vulkan, so that saves a layer); OpenGL ES is the fallback. To do: start it from Ports, buttons,
  sound, screen rotation, then compare both renderers in one game. It needs the user's own game dumps. MIT, its multiplayer code GPL 3.0 or
  later, its logos aren't free to use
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

**Less GPU work** (2026-12-29, details in `docs/gpu-driver-progress.md`): no copy of each frame by the compositor (14-16% of the GPU, in everything), and
RetroArch draws simple games with Vulkan (31-34% instead of 54-63%).

**Less CPU work** (2026-12-29):

| | before | now |
|---|---|---|
| compositor (sway) during a game, share of one core | 17-19% | 4-5% |
| menu process wake-ups per second, idle | 950 | 99 |
| timer interrupts per second, idle menu | 1604 | 659 |
| menu process, idle, share of one core (the rest is decoding its music) | 10.1% | 7.0% |
| "Sparta", first fight, 1608 MHz, 55 s, two runs each | 38.2 / 38.6 fps | **41.1 / 41.5 fps** |

"Sparta" got 40.4 / 40.3 fps from showing frames directly and the kernel without tracing, the rest from the compositor keeping the framebuffer
of each game buffer (wlroots patch 0002) instead of setting it up again for every frame.

**Games start faster** (2026-12-29, from the menu until 60 frames were shown):

| | before | now |
|---|---|---|
| NES | 9.5-9.8 s | **5.5 s** |
| GBA | not measured | 5.5 s |
| PPSSPP | not measured | 6.3 s |
| Mega Drive, "Sparta" | not measured | 6.2 and 9.7 s |
| First start after power-on, NES | 7.6 s | **6.2 s** |
| First start after power-on, PPSSPP | 7.7 s | **6.5 s** |

The first start after power-on is faster since `tsp-preload` reads the needed files into memory once the menu is up (done 6 s after that, lowest
priority; the memory is given back when something needs it). "Before" in these two rows is the same system without it.
1 s of that is counting the 60 frames. From the second start on; the very first start of an emulator compiles its shaders (NES 7.4 s). What it took:
compiled shaders are kept (Mesa 0043), the hotkey helper is only started if it has something to do (configgen 0008, 1 s), the CPU limit for light
systems waits until the game runs (1.3 s), launch animation 0.25 instead of 0.75 s, shorter music fade, BIOS check as a compiled module (0.15 s),
evdev without asyncio (configgen 0010, 0.17 s). Left: 0.7 s loading Python modules, 0.4 s closing the menu's sound (its buffer), 0.6 s RetroArch's menu.
Shaders also no longer compile while playing: PPSSPP used to stop for up to 0.47 s, now 0.012 s at most, from the second start on.

**Boot to the menu is faster** (2026-12-29, seconds after the kernel starts, the time before that isn't measured):

| | before | now |
|---|---|---|
| Kernel done | 2.2 s | **0.9 s** |
| Menu program starts | 8.0 s | **5.3 s** |
| Menu ready | 10.4-11.2 s | **7.7-8.1 s** (8.1 s with the final image `a133-m9`, one boot; one of the earlier ones took 8.4 s) |

What it took: kernel messages below "error" no longer go to the slow serial port (`loglevel=4`; set 7 in `extlinux.conf` to debug), sound and buttons
start while the compositor does (0.4 s), and its libraries are read ahead on two other cores (`tsp-readahead.list`, 1 s). Keeping the font index
on the card gave only 0.1 s, not done. Left: 0.9 s in the first scripts (Wi-Fi firmware, USB, Bluetooth), 2.4 s EmulationStation. For comparison,
[ZyperOS](https://github.com/tarikbc/ZyperOS) names about 2 s to its home screen (own small launcher, no other services first).

**Function tracing off in the kernel** (2026-12-29, GCC, nothing else changed, one core, median):

| | with | without |
|---|---|---|
| pipe between two processes | 9.45 us | **7.90 us** |
| system call | 0.306 us | 0.300 us |
| fork | 18.8 ms | 18.6 ms |

So most of what the LTO kernel below gained was probably this. Kernel live patching needs it and is gone, too; nothing here uses that.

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

Starts, Wi-Fi and the menu work with it. Since several things changed at once, tracing off was tested alone with GCC (above).
