# Why this system?

A complete games system for the **TrimUI Smart Pro**, built on current Linux and an open graphics driver instead of the
maker's old 4.9 kernel and closed driver. It runs from the SD card: take the card out and the stock system starts as before.

*Alpha in preparation. There is no download yet. Every number here was measured on a real console; what isn't finished is at the end.*

## The short version

- **Open graphics driver, as fast as the closed one:** 99% of stock on average, and faster in some scenes
- **Linux 7.3** instead of 4.9
- **A CPU at up to 2 GHz**, and lower speeds by themselves for games that don't need it
- **Vulkan everywhere it helps:** RetroArch and PPSSPP both use it
- **Menu about 8 seconds after the kernel starts**, NES games in about 5.5 seconds
- **More room in 1 GB of RAM** through compressed memory (zram)
- **Never writes to the internal storage**

## Graphics

The stock driver is a closed file nobody outside can fix. Ours is Mesa's open PowerVR driver, with **43 patches** in this repository to make it
work well on this chip (GE8300): a better shader compiler, less work per frame, and several rendering bugs fixed.

| Frames per second really drawn, 1280x720 | stock | this system |
|---|---|---|
| Average of 12 vkmark scenes | 529 | **522** (99%) |
| Blur effect | 104 | **118** (+13%) |
| Edge effect | 311 | **339** (+9%) |
| Cel shading | 367 | **382** (+4%) |
| Desktop | 355 | **356** |

- Vulkan, plus OpenGL 3.2 and OpenGL ES 3.1 on top of it
- Games go **straight to the screen**: no extra copy of each frame, which used to cost 14-16% of the graphics chip
- **Compiled shaders are kept**, so the stutters they cause are gone from the second start on. In PPSSPP the longest stop went from 0.47 s to 0.012 s
- PSP: in the first fight of a heavy game (God of War: Ghost of Sparta), PPSSPP runs at 92-102% speed with Vulkan (with frame skipping),
  against 38-51% with OpenGL

## Kernel

- **Linux 7.3.4**, stock has 4.9.191. Upstream code plus **120 patches** for this chip and board, written so they can be submitted
- **Open boot chain:** mainline U-Boot and Trusted Firmware
- Hardware video decoding: H.264 and H.265 up to 4K, and MPEG-2
- Wi-Fi, Bluetooth, sound, headphones, both sticks, vibration, USB in both directions
- Trimmed for speed: with function tracing off, two programs exchange data 16% faster
- A **watchdog guards the start**: if the console ever hangs while booting, it restarts by itself

## Speed you notice

- **Games start fast:** NES and GBA in about 5.5 s, PSP in about 6.3 s, from the menu to the running game
- The system reads what the first game needs into memory while you are still choosing
- The compositor needs 4-5% of one core during a game, the rest is for the game
- **zram:** 512 MB of compressed swap in memory. In a test it packed 320 MB into 193 MB, and nothing was closed

## Battery and heat

- **The idle menu draws nothing at all.** No graphics work until you press something
- NES, Game Boy, Mega Drive, Master System, Game Gear and Doom run at 1.2 GHz by default and stay at 58-60 frames per second. That kept
  the CPU 4.5 °C cooler
- A power mode for each system and game, in the menu
- Warns at 10% and 5%, then turns off cleanly before the battery is empty

## Made for playing

- **EmulationStation, RetroArch and PPSSPP**, based on Knulli, with NES, SNES, Game Boy, GBA, Mega Drive, arcade, PS1, N64, Dreamcast, PSP
  and more
- **Its own look**: a console-style home screen with big cards, made for this screen, only 1.4 MB
- **PortMaster** included, for native ports of PC games
- **Press Menu in a game** for a short menu: save, load, options, cheats, shaders, exit
- Menu + volume changes the brightness, in every program
- If a system image is broken, the console can fall back to another one on the card by itself

## Open and private

- All our patches and build scripts are in this repository
- No closed graphics driver, no stock files, no games and no BIOS files in the image
- **Remote login is locked** until you add your own key
- One tap makes a bug report, with network names, passwords and addresses masked

## What isn't there yet

- **Sleep is light sleep:** it uses more battery than it should. Deep sleep is being worked on
- **Other consoles:** so far it has only run on one Smart Pro. Yours may need different memory timing
- PS1, N64 and Dreamcast have hardly been tested, and Dreamcast needs its BIOS
- Battery life in hours hasn't been measured, and heavy games get hot without a fan
- The Wi-Fi and graphics chips still need the makers' closed firmware. The Wi-Fi one is copied from your console's own storage at the first start

Details and measurements: [graphics driver](docs/gpu-driver-progress.md), [games system](docs/os-knulli.md),
[alpha checklist](docs/alpha-checklist.md).

It isn't an official Knulli release. The port of Linux, U-Boot
and Trusted Firmware to this console was started by leow149, and this project builds on it. Thanks also to the people behind Linux, Mesa, U-Boot, Knulli, Batocera, RetroArch and PPSSPP.
