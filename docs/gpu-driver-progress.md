# GPU driver progress: open PowerVR driver vs the stock driver

Work log for making the open Mesa driver (GE8300) faster than the vendor driver. Goal: beat the
stock numbers in `gpu-perf-vs-stock.md`. Newest results are added to the tables below.

Method: one change at a time, each benchmark is run once, with pauses because the console throttles
when hot. A change is kept only when the images stay the same (+-1/255 where 16-bit floats are used) and the
correctness suite passes.

## Where it stands

| vkpass, 720x1280, median ms | open | stock |
|---|---|---|
| flat | 1.69 | 1.63 |
| texture | **2.47** | 2.54 |
| texture, blended over a background | **2.62** | 2.63 |

| 1280x720 headless, fps really drawn | open | stock | open vs stock |
|---|---|---|---|
| clear | 1012 | 1058 | 96% |
| vertex | 625 | 644 | 97% |
| texture | 616 | 624 | 99% |
| texture anisotropy=16 | 589 | 619 | 95% |
| shading gouraud | 494 | 504 | 98% |
| shading blinn-phong-inf | 494 | 499 | 99% |
| shading phong | 401 | 403 | 100% |
| shading cel | 382 | 367 | 104% |
| effect2d edge | 339 | 311 | 109% |
| effect2d blur | 118 | 104 | 113% |
| desktop | 356 | 355 | 100% |
| cube | 836 | 861 | 97% |
| average of the 12 scenes | 522 | 529 | 99% |

**Faster than stock: edge, blur, cel. Equal (within 1%): desktop, phong, blinn-phong-inf, texture. Behind by 2-5%: gouraud, cube, vertex, clear,
anisotropy=16.** One full run each of vkmark's default list (10 s per scene) with `tools/gpu/fpsreal.sh`, same console: ours with Mesa
0039 and Linux 0112, stock is NextUI on the stock kernel and driver. vkmark's own score counts frames that stock hasn't drawn yet,
see "Stock measured again". The scenes rotate, so only compare runs of the same length.

Patches: `patches/mesa/0011` to `0042`, `patches/linux/0101` to `0118`.

## Done

1. **Two multiply-adds per instruction group** (`pco_pair.c`, new op `fmad2`). The hardware can issue
   two float MADs per group, the compiler only ever used one. Adds and multiplies are rewritten as
   exactly equivalent MADs (`a*1+b`, `a*b-0`). Also folds `clamp(x, 0, 1)` into the instruction that
   computes x.
   - 48 test images (24 shaders, with and without blending) are bit-identical to the old driver.
   - Full-screen pass time: independent ALU x64 12.6 -> 7.9 ms, 8 texture reads 14.0 -> 10.2,
     normalize/reflect/mix 7.3 -> 5.9, blended texture 7.0 -> 5.7. Dependent chains do not change.

2. **Uniform buffers are loaded once per draw** (`pco_nir_ubo_push.c`, up to 64 dwords, as Vulkan push
   constants already are). One vec4 3.38 -> 1.83 ms per pass, four 11.6 -> 3.1, phong +31%. Skipped
   for robust buffer access and update-after-bind descriptors. 48/48 images identical; `vkubo` tests
   dynamic offsets, vertex reads, out-of-range reads that are not executed, and changed data.
3. **Packs and unpacks access the tile buffer directly** instead of through a temporary.
4. **No fence after varying interpolation** (kept when registers overlap). Flat 1.82 -> 1.67 ms.
   Images and the whole correctness suite pass without it. `PCO_DEBUG=ditr_fence` restores it.
5. **Blending with F16SOP/U8MAD** (`pco_sop.c`, encoding in `f16sop-encoding.md`). Reading the
   destination, blending and packing to RGBA8 is one instruction instead of about 13 cycles. Handles
   premultiplied, `SRC_ALPHA`, additive and multiply blending, and plain RGBA8 output. Blended texture
   over a background 4.8 -> 2.8 ms. 48/48 images within +-1/255 of the old driver (values are rounded
   through 16-bit float, so they are no longer bit-identical). `PCO_DEBUG=no_sop` turns it off.

6. **Submissions no longer block the CPU.** The queue waited on the CPU for the earlier submission; now
   the GPU waits. `PVR_SYNC_SUBMIT=1` restores it. 6 shaders x 123 frames: no differences.
7. **Pass after register allocation** (`pco_post_ra.c`): two copies share a group, and waits for
   texture reads and varyings sit at the first real use. `PCO_DEBUG=no_post_ra`.
8. **Constants are loaded once per draw** into shared registers (`pco_const_imms.c`, up to 16).
   `PCO_DEBUG=no_imm_push`.
9. **One-cycle pack to 16-bit float** for sRGB targets, and multiply sources are swapped or copied so
   that more MADs can be paired. 48/48 images identical.
10. **Vertex work overlaps the pixel work of the previous frame.** Needs a kernel and a Mesa change:
    - Kernel (`pvr_job.c`, `pvr_queue.c`): a geometry job depends on the previous fragment job only to
      keep the submission order, but the driver turned that into a firmware wait for completion.
    - Mesa: geometry skips the wait for earlier fragment jobs, unless a barrier, render pass
      dependency or semaphore asks for it.
    - vertex 534 -> 608 fps, phong 246 -> 285, desktop 331 -> 351, blur 80 -> 83.
    - `tools/gpu/vkdep.c` reads the previous submission's image in the vertex shader. 5 ways to declare
      the dependency: 0 of 8 frames wrong each. With the waits removed altogether 4 of the 5 fail,
      so the test does detect the problem. Correctness suite passes.
    - The first version of the kernel fix still waited in every second frame: the scheduler keeps one
      dependency per fence context, so the ordering fence replaced a real, older one and was then
      waited for. Now the replaced one is remembered and waited for. cube 731 -> 776.
    - Built into the boot kernel and running.

11. **Only the used texture channels are fetched** (`shrink_smp` in `pco_nir.c`). The driver always asked
    for 4. Eight samples: 1 channel 6.52 -> 5.16 ms, 2 channels 6.67 -> 5.61, 3 channels 7.21 -> 6.45,
    4 channels no change. 48/48 images identical.
12. Copies are paired across waits, and a constant that needs a copy is copied once. edge 19 -> 17
    groups, phong 37 -> 36.

13. **Vertex shaders** (Mesa 0012): instructions that read vertex inputs are paired, and consecutive output
    writes become one repeated instruction. phong 51 -> 30 groups, about +2% fps. 70/70 fragment images and two
    heavy vertex shaders (`vkfs vert=`) identical to the build before; the original driver differs by at most
    1/255 on those two.
14. **Tail pointer memory in the system level cache** (Mesa 0012): cube 806 -> 816. The other tiling buffers
    (vheap, macrotile array, mlist, region headers) make no difference.
15. **Firmware code and data cached for the MIPS firmware processor** (Linux 0103): idle time between two
    clears 0.078 -> 0.067 ms. 8 of 8 suspend/resume cycles work.
16. **No firmware wait for a job of the same queue** (Linux 0104): clear 884 -> 892, cube 808 -> 815,
    vertex 617 -> 625, the same in both directions of the A/B.

17. **`max(x, 0)` folded into the multiply-add that computes x** (Mesa 0013): phong 296 -> 304, cel 271 -> 276,
    blinn-phong 397 -> 414. 72/72 images identical.
18. **Shared texture coordinates calculated in place** (0014): blur 84 -> 92, 59 -> 55 groups. **Constants split
    before the last optimization round** (0015): cel 276 -> 280, 43 -> 40 groups.
19. **383 KB of needless memory clearing per transfer job removed** (0016), found with `perf`. A queued 1280x720
    clear takes 0.95 instead of 1.07 ms, vkmark clear 883 -> 967. This was the "0.1 ms slower when others are
    queued": CPU memory traffic slows the GPU down.
20. **Pixel merging** (0017) was always switched off. phong 303 -> 349, cel 282 -> 325, blinn-phong 413 -> 450.
    16 images of an indexed mesh with small triangles (`pmcmp.sh`: flat and smooth inputs, derivatives, textures,
    discard, blending) are bit-identical. Still off with multisampling and fragment atomics: not tested.
    Occlusion queries with it are not tested either.
21. **Framebuffer reads fold into the unpack across other instructions** (0018): 13 -> 11 groups in blending over
    RGBA8. No measurable change in `desktop`. 60 blend images identical (`blcmp.sh`).
22. **Headless swapchains return the image that was presented first** (0019). Before, an image that was still being
    rendered was often returned, so vertex work had to wait for it. cube +2%, clear +1.5%, others about +1%.
    **Only for headless swapchains**: this removes a distortion of the benchmark, games on the screen don't gain.
23. **At most one CPU clock change per 10 ms** (`rootfs/etc/cpufreq.sh`, default 1 ms). Light scenes caused 500
    changes per second. clear 987 -> 1015, cube 820 -> 833. Any fixed clock gives the same gain, even 816 MHz,
    so it's the changes that cost, not the speed. Applies to everything, not only to the GPU. It's a system
    setting, not part of the driver.
24. **Registers are allocated in as few blocks of 8 temps as possible** (Mesa 0020). 74/74 images identical, suite
    passes. No vkmark shader needs fewer blocks with it so far. edge 270 -> 281 and blur 93 -> 96 are a luckier
    register assignment (see below), not a rule. Not in the vkmark table yet.
25. **Register bank collisions avoided, temps allocated per vector component** (Mesa 0021). phong 351 -> 365,
    cel 330 -> 335. 74/74 fragment and all mesh images identical, suite passes.

- **Iterate and sample in one instruction (ITRSMP)** (`pco_itrsmp.c`): no ALU group for the sample, no wait for the
  coordinates, no temps for them. Fences for iterations are placed after waits are final, and the allocator avoids
  them. edge 274 -> 309, blur 97 -> 100 (2 s runs, not the full list). 74 fragment, 16 mesh and 60 blend images are
  identical, the suite passes.
- **Texture coordinates calculated per vertex** (`pco_nir_link_coords.c`), **on by default** since 2026-12-28 (decided by
  the project owner). edge 309 -> 338-350, blur 100 -> 117-119. It changes 18 of 76 images and the 20 blended `tex1`
  images, all by at most 1/255, because interpolating a sum rounds differently than adding after interpolation.
  - **Switch**: the driver option `pvr_link_coords`. With `false` all 76 images are identical to the original driver.
    For one program: `pvr_link_coords=false <program>`. For all or some of them, in `/etc/drirc` or `~/.drirc`:
    `<driconf><device driver="pvr"><application name="all"><option name="pvr_link_coords" value="false"/>`
    `</application></device></driconf>` (add `executable="..."` to `application` for a single program).
    Only `true` and `false` work, `0` is ignored. The shader cache keeps both variants apart (tested).
  - **Bug found before turning it on**: the vertex shader read uniforms that the application had only synchronised for
    the fragment shader. 10 of 10 frames had old uniforms after a barrier or an event. Barriers, events and semaphores
    for uniforms now include the geometry job. Test: `tools/gpu/vklink.c`.
  - The state before is tagged `checkpoint-before-link-coords` in all three repositories, and the driver is on the
    console as `/mnt/data/edge/root/checkpoint/before-link-coords.so`.

- **Compare with a constant and select in one group** (`O_FADD_CSEL`): cel 40 -> 39 main groups and one bitwise group
  less, 336 -> 345 fps (stock 386), phong unchanged at 366 (stock 422). All test images identical, plus a shader with
  64 comparisons in every form including ties, NaN and infinity (`tools/gpu/cmpsel.frag`, 46 of them fused).

- **Reordering for pairs** (`reorder_block` in `pco_pair.c`), newer than the table: phong 368 -> 380, cel 347 -> 354,
  blinn-phong-inf 454 -> 469 in 2 s runs. Images identical, suite passes.

- **Common products factored out** (`pco_nir_factor.c`): `(r * k) * x, (g * k) * x, (b * k) * x` becomes `t = k * x` and
  one multiplication per channel. phong 32 -> 29 main groups, 380 -> 389 fps; blinn-phong-inf 18 -> 16, 469 -> 473.
  It reorders multiplications, like Mesa's other inexact optimisations. No test image changed.
- **Compare and select with zero in one group** (`O_CMP_SEL`, `O_CMP_SELZ`), conditions shared by several selects are only
  evaluated once, and F16SOP clamps for both channels if one of them is in range anyway. cel 37 -> 34 main groups,
  354 -> 372 fps. New test shader `tools/gpu/cmpzero.frag`. It and `minmax` caught two compiler aborts in the first
  versions, both fixed. With `pvr_link_coords=false`: 78/78 fragment, 16 mesh, 60/60 blend images identical, suite passes.

### CPU cost of a draw and of a render pass (Mesa 0033, 0034, 2026-12-28)

vkmark has few draws per frame, so it never showed this. `tools/gpu/vkrec.c` measures the CPU time to record and submit
1000 draws with one kind of state change each (one run, CPU fixed at 1.32 GHz, 56-70 C):

| us of CPU per draw | now |
|---|---|
| draw only | 0.44 |
| other vertex buffer | 1.08 |
| push constants | 6.4 |
| dynamic uniform offset | 5.4 |
| other texture set | 5.4 |
| other pipeline | 7.6 |
| mix as in a game | 8.2 |
| one render pass per draw | 20.7 |
| ending and freeing 1000 draws of the mix | 2574 |

- **Spill memory** (0033): each upload of descriptors or push constants allocated spill memory for all instances of the GPU,
  16 KiB, also for shaders that don't spill. Every 8 draws that was a new buffer from the kernel. Now only if the shader spills.
  The allocator also keeps 16 free buffers instead of one.
- **Control streams** (0034): each render pass created and freed its own 4 KiB buffer (5 system calls). Now up to 64 are kept.
- In a real game ("Sparta", first fight, about 790 draws and 15 passes a frame): **21.9 -> 28.8 fps**, its render thread
  63 -> 27 ms a frame, the GPU 66 -> 91% busy. Its log on stock says 28 to 31. One run each; the old driver's run was also
  hotter (79-82 C, CPU at 1.6 to 1.8 GHz) than the new one's (74 C, 1.8 GHz).
- Checked (`tools/gpu/verify.sh`): check.sh passes, 156/156 shader images, 60/60 blends and all mesh images identical. Shaders
  that spill: see the next section.

### Drawing to an image while reading it (Mesa 0035, 2026-12-28)

`VK_EXT_attachment_feedback_loop_layout`, with barriers inside of a render pass. A program that reads what it has drawn doesn't
need to copy the image first. In "Sparta": 13 -> 5 copies a frame, 28.8 -> 30.2 fps (one run each, CPU at 1.80 and 1.88 GHz, so
the gain in fps is likely but not certain), GPU 91 -> 88% busy. `vkfbloop` passes in 4 of 4 cases, check.sh passes, 156/156 shader,
60/60 blend and 16/16 mesh images identical.

### Shaders that need more registers than there are (Mesa 0036, 2026-12-28)

- **Wrong results, a bug in upstream's compiler:** all values spilled to memory were loaded to the same register, so an
  instruction that reads two of them got one of them twice. Every pixel was wrong. Now each has its own register.
- Compiling was slow: the registers were allocated again after each spilled value. Now several are spilled at once,
  11 -> 3 s with 43 values and 21 -> 4 s with 83. Drawing takes 10-15% longer with about 50 values, but 50 -> 79 ms in a
  shader with only 13, as 5 more registers are reserved.
- `tools/gpu/spillint.py` writes such shaders and knows the exact result. 6 that spill 50 to 90 values: 3 wrong before, 0 now.
  The old test images never had a shader that spills. 156/156, 60/60 and 16/16 images identical, check.sh passes.
- No shader seen so far in vkmark, EmulationStation or the emulators is known to spill, so this won't change their speed.
- `PCO_DEBUG=ra_force_spill` never ends, so it's no use as a test.

### Small passes that load their image (Mesa 0037, 2026-12-28)

Firmware trace of one frame of "Sparta" (first fight, 41 ms of GPU time): main scene 10 ms of pixels and 6 ms of vertices, 14 small
effect passes of 1.0-1.8 ms each (19 ms together), scaling to the screen 3 ms, the compositor's copy 3 ms. The shaders of the
small passes are short (5-42 main groups), a pass of that size should take about 0.3 ms.

- **A pass with `LOAD_OP_LOAD` read and wrote every tile of the framebuffer**, also where nothing was drawn. Those tiles already
  have the right contents in memory. Now only clears process empty tiles.
- **Unmodified depth was stored** (and loaded for that) if the render area was smaller than the image, and loaded if nothing tests it.
- `vkarea` in a 480x272 image, before and after: 449x137 0.65 / 0.48 ms, 256x96 0.61 / 0.46 ms, 449x137 with D32S8 loaded and
  stored 1.02 / 0.64 ms. Full-size passes are the same as before.
- **"Sparta": 30.2 -> 37.6 fps** (one run each; the new one was hotter, 84 instead of 79 C, and its CPU slower, 1.70 instead of 1.88 GHz).
- Risk checked: a render that runs out of geometry memory is split, and its tiles must not get lost. `vksplit` with a test build
  limited to 4 MB (`PVR_GLOBAL_FREE_LIST_MAX_SIZE`): 90 split renders in the trace, 12 of 12 cases right. 156/156, 60/60 and 16/16
  images identical, check.sh passes.

### Vertex work that waited for no reason (Mesa 0038, 0039, Linux 0112, 2026-12-28)

`fwtrace_jobs.py` on a frame of "Sparta" with 0037: the pixel unit was idle for 4 ms while the main scene's vertices were processed,
although those could have been done during the frame before.

- **Two sets of render target data per framebuffer** (0038): the third pass in a row to the same framebuffer waits for the pixels of
  the first, and all vertex work behind it too. Framebuffers used that often get up to 4 x 2 sets.
- **A barrier with `ALL_COMMANDS` for the transition to `PRESENT_SRC`** (0039): the next frame's vertex work waited for the last pixel
  job of this one. Vertex shaders can't use an image in that layout, so geometry doesn't wait any more. The same goes for the
  attachment and transfer layouts. Not with transform feedback, which could write what earlier pixels read.
- The kernel waited on the CPU for busy render target data, 0.3 ms each time. Now the firmware does (Linux 0112).
- "Sparta", average fps of the whole fight (about 70 s, one run each): 0036 29.1, 0037 36.6, 0038 37.9, 0039 38.3. GPU 98 -> 91%
  busy: the game's own threads (`pk-lists` 90% of a core) and the heat (CPU at 1.32-1.8 GHz, 87 C) are limits now too.
- 156/156, 60/60 and 16/16 images identical with 0038 and 0039, check.sh passes.
- vkmark doesn't change, its scenes are full-screen passes: score 529, really drawn fps 0-1% below the table above (start at 62 C
  instead of 60). 0037 against 0039 in turns: clear 1015 / 1012, cube 841 / 835. vkpass flat 1.69, texture 2.47, blended 2.62 ms.

### Rotated output without the compositor's copy (Mesa 0040, 0041, sway patch, 2026-12-28)

The panel is portrait, so sway drew every frame again to turn it: 3 ms of GPU time (12% of a "Sparta" frame), in every full-screen
program. Now the program's own rendering writes the turned picture and the display reads it directly.

- **The tile writer (PBE) rotates for free**: `PBESTATE_REG_WORD0.rotation`. It turns around the last line or column *inside the clip
  rectangle*, not of the surface: with a partial render area the picture lands shifted. The address is corrected for that, which
  works for 4-byte formats only. Test: `tools/gpu/vkrot.c`.
- The Wayland WSI uses it if the only output is turned by 90 or 270 degrees and as large as the swapchain. Output transform 90 is
  rotation 3, 270 is rotation 1.
- What reads such an image (load, copy, sampling) gets an upright copy, made right before. Rare in practice: none in the menu.
- Off: `PVR_ROTATE_SWAPCHAIN=0`. Refused for storage images; input attachments and feedback loops only with Zink.
- "Sparta" fight, average of the last 70 s, one run each: 39.1 -> 41.7 fps (first build), 42.1 (final driver code, but with the
  picture upside down, see below), 41.9 (final, with the game's overlay). After the fight it runs at 60. Compositor GPU time in EmulationStation: 181 -> 0 ms per second.
- Checked: `vkwsi` 16/16 the same with and without rotation, also with 4 MB of parameter memory; check.sh passes, 156/156 images, 16/16
  meshes. EmulationStation and RetroArch (Zink) are shown directly.

**Upside down at first, and why the check didn't see it.** sway 1.9 adds a buffer's transform instead of taking it back when it draws
the window itself, 180 degrees off (fixed in 1.10). A screenshot makes sway draw. So screenshots were right only with the driver
wrong, and the panel showed it upside down. `patches/sway/0001` fixes sway. **Don't judge scan-out by screenshots:** `tools/gpu/dumpfb.c`
writes what the display controller reads. Now direct and drawn picture are identical (0 of 921600 pixels differ).

**The menu lost the direct path after each game**: sway takes full screen away from a window when another gets it. `tsp-session-app` now
gives it back when a window closes.

**An older bug found on the way (0040):** if parameter memory ran out in a pass that clears or doesn't load its attachments, the rest of the
pass started with the clear colour or without a load program: missing parts, and sometimes a GPU hang ("Guilty lockup"). Partial renders
now always go through the scratch buffer. A first, narrower fix covered passes without load operations only; `split_clear` still failed with
100000 and 200000 triangles at 4 MB. Test different triangle counts, not one.

### Blending that keeps alpha (Mesa 0042, 2026-12-29)

The one-instruction blending was only used if alpha is blended like the colours. Games often keep it: alpha isn't in the write mask, or it
is blended with `ZERO, ONE`, which is what PPSSPP sets for every blended draw when the game doesn't use the stencil buffer. Now covered,
and "screen" blending (`ONE_MINUS_DST_COLOR, ONE`) too. `tools/gpu/kcmp.sh`, a textured layer of 720x1280 over a background, median ms:

| alpha not written | before | now | |
|---|---|---|---|
| no blending | 3.01 | 2.12 | -29% |
| `ONE, ONE_MINUS_SRC_ALPHA` | 3.70 | 2.46 | -34% |
| `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` | 4.08 | 2.46 | -40% |
| `SRC_ALPHA, ONE` | 3.48 | 2.46 | -29% |
| `DST_COLOR, ZERO` | 3.46 | 2.45 | -29% |
| `DST_COLOR, ONE_MINUS_SRC_ALPHA` | 3.94 | 2.94 | -25% |
| `ONE_MINUS_DST_COLOR, ONE` (also with alpha) | 3.66 | 2.43 | -34% |

Checked: 54 blend images, colours within 1/255, alpha exact; suite passes, 156/156 images and 16/16 meshes identical. Not covered: a
constant source alpha with `ONE, ONE_MINUS_SRC_ALPHA` (the compiler has already folded `1 - alpha`), sRGB targets, masks that leave out
other channels than alpha.
Tried and wrong: `src * (1 - dst) + dst` written directly, with dst as the 8-bit addend of the colour terms ("V is U8" in
`f16sop-encoding.md` doesn't work that way there). `src + dst * (1 - src)` is the same and only uses proven parts.
**In real games it hardly shows** (2026-12-29, old and new driver in turns, fan on):

| | before | now |
|---|---|---|
| "Sparta", first fight, CPU at most 1608 MHz, average of 56 s | 38.3, 37.7 fps | 38.2, 38.6 fps |
| PPSSPP with Vulkan, saved scene, GPU busy over 6 s | 68, 62% | 61, 61% |

Within the spread between runs (PPSSPP's first run also had 20% more GPU jobs). Both games wait for the CPU there; it may help in scenes with
many transparent layers. PPSSPP test: `os/ppsspp-gpu-ab.sh` (needs `os/ppsspp-test.sh` as `/root/ppt.sh` and both drivers as `/mnt/os/drv-old.so`
and `drv-new.so`).
In "Sparta" the GPU is idle for about 19% of the time, in one gap of about 5 ms per frame, waiting for the game's CPU side. Gaps between jobs
are negligible, so the driver isn't the limit there.

Two copies of a comparison that write to the same files give false differences: `kcmp.sh` has its own folder per run.

### The compositor's copy again: our own image (wlroots patch, 2026-12-29)

Our own image has sway 1.10 with wlroots 0.18.2 instead of the ready-made system's sway 1.9, and there **every program's frames were still copied**,
about 170 jobs/s and 14-16% of the GPU in the menu and in all games. For a rotated buffer, wlroots compared the source box, which is in buffer coordinates (720x1280), with
the size after rotation (1280x720), and so never showed it directly. Fix: `os/knulli/board/allwinner/a133-mainline/patches/wlroots/0001`.

- GPU time of the compositor: menu, moving 16.6% -> 0; NES and PPSSPP: it isn't in the list of GPU users any more.
- What the display reads is the same picture as with the copy, in the same orientation (`tools/gpu/dumpfb.c`: 0.0% of the pixels differ in a game).
- "Sparta", first fight, CPU at most 1608 MHz, average of 55 s: 38.2, 38.6 -> **40.4, 40.3 fps**, together with the kernel without function tracing
  (`docs/alpha-checklist.md`). The runs before were made earlier the same day, not in turns.

### Shader cache (Mesa 0043, 2026-12-29)

The driver created a pipeline cache and a disk cache, but never put anything in them, so every start of a program compiled all of its
shaders again, much of it in the middle of playing. Now compiled shaders are kept, in the program's own pipeline cache and on the card
(`/userdata/system/.cache/mesa_shader_cache`). Time in the driver for creating pipelines, per start (menu to 40 s of play):

| | pipelines | before | now, from the second start on |
|---|---|---|---|
| RetroArch, Vulkan, NES | 45 | 1.6 s | 0.02 s |
| PPSSPP | 96 | 13.0-15.4 s, longest 0.47 s | 0.09 s, longest 0.012 s |
| "Sparta" | about 200 | 22.6-22.9 s, longest 0.22 s | 0.05 s, longest 0.001 s |

The first start gains, too, where a program creates the same pipeline several times (RetroArch: 32 of 47).

"Sparta", scripted first fight at 1608 MHz, one run each (the first 10 s are loading):

| | before | first start with the cache | second start |
|---|---|---|---|
| average | 41.5 fps | 39.9 fps | **42.2 fps** |
| slowest frame of each second, average | 52 ms | 60 ms | **37 ms** |
| slowest frame of all | 1185 ms | 1486 ms | **231 ms** |

- The key is computed before the SPIR-V is translated, because that is half of the time. It has the shaders, the layout, the render targets, and
  the compiler's inputs collected by the same functions that prepare them for compiling, so a new input there ends up in the key.
- Not cached: statistics and internal representations asked for, YCbCr conversions, any `PCO_DEBUG`, `PCO_DEBUG_PRINT` or `PCO_SKIP_PASSES`.
- A new driver build or another `link_coords` setting uses other cache entries.
- Checked: all 352 pipelines of the three programs compiled a second time in a new process, every result the same to the byte as the
  cached one. check.sh passes, 156/156, 60/60 and 16/16 images identical to 0042 with an empty **and** with a filled cache.
- `tools/gpu` scripts turn the disk cache off, so compile times are still measured. `NC=0` turns it on.
- **Not seen before:** benchmarks that restart a program now differ between the first and the later starts. Start once before measuring.

### RetroArch: Vulkan instead of OpenGL (2026-12-29)

Simple games used more than half of the GPU, only to scale the picture and draw the frame around it. With RetroArch's own Vulkan
driver instead of OpenGL (Zink), same game, same shader ("sharp-bilinear-simple", the default), all at 58-59 frames/s:

| GPU busy | OpenGL | Vulkan |
|---|---|---|
| NES (2048) | 54% | **31%** |
| SNES (Classic Kong) | 55% | **32%** |
| GBA (SpaceTwins) | 63% | **34%** |
| Mega Drive (Old Towers) | 55% | **33%** |
| Doom | 57% | **33%** |
| CPU, NES, of one core | 54% | 43% |

- The picture is the same within 1/255 (22343 of 921600 pixels differ by 1).
- The menu only found this shader for OpenGL and RetroArch then silently drew without one (21% GPU, edges look different): **check that both sides
  load a shader before comparing**. `usr/share/knulli/shaders/interpolation/sharp-bilinear-simple.slangp` adds it. Without `scale_type0 = viewport`:
  that line costs an extra pass (41% instead of 31%).
- Default now for cores that draw with the CPU, if the selected shader exists for Vulkan (`os/knulli/patches/0005`). Otherwise OpenGL as before, tested
  with "sharp-shimmerless". Not changed: Flycast and mupen64plus-next, which draw with OpenGL themselves. OpenGL can be forced with
  `<system>.gfxbackend=opengl` in `knulli.conf`.
- Checked: 5 systems, picture, buttons, RetroArch's menu (Menu + B), quitting (Menu + Start), ten starts and ends in a row (no GPU errors, no memory lost).
- Less GPU time doesn't make these games faster, they already run at full speed. It should save battery: not measured.

### Looked at without a gain (2026-12-29)

- PPSSPP's emulation thread: 65% recompiled game code, 24.5% PPSSPP spread over many small functions (the largest 3.2%), 8.7% libc, 1% kernel.
  Better compiler options could give 2-3% at most. The memory clock is the same as stock's (792 MHz).
- Transparent huge pages "always" or "madvise", PPSSPP at 1608 MHz: 1338, 1309 or 1368, 1294 jobs/s. No difference, stays "always".

## Stock measured again (2026-12-28, NextUI on stock's kernel 4.9.191 and driver)

- **vkmark's fps are too high for stock.** The stock driver lets about 180 frames queue up, and vkmark counts frames when
  they are submitted. `tools/gpu/backlog.c` (LD_PRELOAD) measures how long the GPU still works after a scene ends:

| fps, 10 s per scene | stock, counted | stock, really drawn |
|---|---|---|
| vertex | 661 | 644 |
| texture | 639 | 624 |
| texture anisotropy=16 | 634 | 619 |
| shading gouraud | 523 | 504 |
| shading blinn-phong-inf | 517 | 499 |
| shading phong | 422 | 403 |
| shading cel | 386 | 367 |
| effect2d edge | 328 | 311 |
| effect2d blur | 121 | 104 |
| desktop | 372 | 355 |
| cube | 878 | 861 |
| clear | 1058 | 1058 |
| score | 553 | - |

  Short runs exaggerate it more (vertex 1 s: 823). Ours has 3-33 ms left, so our counted fps are right.
- Memory controller timings are the same as ours by calculation, except write-to-read (stock 18, ours 19 cycles) and tRFC
  (stock 280 ns, ours 180 ns). GPU 702 MHz, MBUS 528 MHz as ours. So memory timings don't explain the gap.
- **CPU voltage:** stock sets it with a regulator at I2C 0x41 (`tcs4838`, SYR827 compatible), and `dcdc1` stays at 0.94 V.
  Our device tree scaled `dcdc1`, so our CPU stayed at the boot loader's 1.00 V even at 1464 MHz. Fixed in Linux 0106,
  checked by reading the regulator's register at every speed.
- **CPU speed:** stock's kernel goes up to 2000 MHz (table `c0`: 1416 MHz 1.02 V, 1608 1.10, 1800 1.18, 2000 1.25), stock's
  `preload.sh` allows all of it with `ondemand`, NextUI limits it to 1800 MHz. Ours goes up to 2000 MHz since Linux 0107, with
  the voltages of `c0` (`tools/cpustress.sh`: no errors on 4 cores up to 1800 MHz as far as the 80 C limit allows, and on one
  core at 2000). It gains 0-1.5% in the light scenes.
- **Anisotropic filtering:** stock draws the same image for 2x, 4x, 8x and 16x (`tools/gpu/aniso.frag`). It is our 2x
  (and 4x) image within 1/255, so stock doesn't do real 16x. Ours does, at 5 times the cost in this extreme test. In vkmark's
  scene 2x and 16x cost us nearly the same: turning it on at all costs 5%, on stock 1%. Not explained yet.

## Findings

- The light scenes (vertex, texture, gouraud, desktop, clear) did not get faster with 702 instead of 696 MHz (full runs
  before and after). So the GPU core clock doesn't limit them. Memory latency is a candidate, not proven.

- Fewer groups are not faster if they read more than 4 different temps: there are 4 banks, so that always takes another
  cycle. The first version of the reordering ignored it: cel had 2 groups less and went from 347 to 337 fps.

- Every main instruction group costs 0.164 ms per 1280x720 layer, whatever it contains. Control groups (iterations,
  waits, ITRSMP) are not part of that.
- blur is not limited by ALU groups anymore with `link_coords`: 38 -> 25 main groups only gave 117 -> 119 fps.

- **The gap in light scenes is a fixed cost per frame** of about 0.15-0.23 ms, not pixel speed. A clear costs
  0.90 ms of GPU time when nothing else is queued (stock's whole frame is 0.94), but 1.01 ms when jobs follow
  each other, plus about 0.05 ms idle. `vkclr` shows the same fixed cost of about 0.14 ms at 1280x256, for one
  image or four in turn.
- Pixel cost is about 1.0 ns at every size and limited by memory writes (`perfcnt`: write stall 2/3 of the time).
- An empty geometry job takes 0.1 ms alone and 0.46 ms while pixels are drawn.
- `vkmark clear` is a transfer job (`vkCmdClearColorImage`), it has no geometry.
- Stock's headless surface only offers 32-bit formats, so stock does not win by using 16-bit colour.

- **What limits the rest** (firmware trace at three resolutions, `clear` and `cube`):
  - The fixed cost of a pixel job is only 0.03 ms.
  - The firmware needs about 0.1 ms (clear) to 0.2 ms (scenes with geometry) between two pixel jobs
    with tracing on. That is Imagination's firmware, not the driver.
  - Cheap pixels run into a fixed rate of about 1.3 pixels per clock. The number of tiles in flight, linear
    or tiled targets, and a texture read make no difference. The memory bus registers are the same as on
    stock (`vendor-notes/gpu_regdump`), and in both dumps the cache stalls on writes for a third of the time.
- **Texture reads are not free**: about 0.05 ms per returned channel and full-screen sample. Saving ALU groups
  did not make `edge` faster, so the group rule below only holds for ALU heavy shaders.
- **Pixel shader cost is about 0.165 ms per ALU instruction group** per 1280x720 layer. Waits are
  free. This holds for texture shaders too, so saving groups is what counts.
- Blur needs about 60 groups with 32-bit floats. Stock's 121 fps would fit about 45, so it probably uses
  16-bit math there (inferred, not checked).

- **A uniform buffer read costs about 2 ms per full-screen pass.** `flat` 2.0 ms, one UBO vec4 3.4 ms,
  four separate UBO vec4 11.6 ms. Every pixel loads the value from memory again.
- **Clocks compared with stock** (2026-12-28, clock controller dumps in `vendor-notes/gpu_regdump` and live values):
  - GPU: was 696 MHz, stock has 702 MHz. **Fixed** (Linux 0105). The PLL register now has the same dividers as on stock.
    phong 380 -> 383, cel 354 -> 357.
  - DRAM 792 MHz, MBUS 528 MHz, AXI = CPU / 2, AHB 200 MHz: the same as on stock.
  - CPU: runs at the speed it reports (cycles counted at 408, 816, 1200 and 1464 MHz). `schedutil` picks 1080 MHz in
    light scenes; locked to 1464 MHz clear and cube only gain 1% and 0.6%. So it stays at `schedutil`.
  - Which governor stock used in its benchmark run isn't known.
  - `/etc/cpufreq.sh` is applied after a reboot (tested).
- Constants that are not in the constant table are loaded again for each use (0.8 four times in phong).

- **Varyings**: the first one costs 0.23 ms per frame in the mesh scenes, no matter how many components or whether
  it is flat, each further component about 0.04 ms. The interpolation itself is free. Vertex shading costs next
  to nothing there (a trivial vertex shader gives the same fps).
- **Memory setup is the same as on stock**: DRAM 792 MHz, memory bus registers; refresh timing fits the chip (180 ns
  every 3.9 us). The other DRAM controller timings of stock are not known.
- **Temps are in 4 banks**, in the order 0 1 2 3 3 2 1 0, repeating every 8. A group that reads two temps of the same
  bank, or writes two, needs another cycle, and a group that waits for its result stalls. A chain of dependent MADs
  takes 16.5 or 23 ms depending only on the register numbers. It matters over at least 3 groups of distance, less
  with each. Independent groups don't care. Measured by setting the registers of every group by hand.
- **The number of temps only matters for shaders that wait for textures**: edge 274 fps with 16, 244 with 17-24, 231
  with 25-32, 193 with 48. blur 97, 95, 91, 79. cel and phong run at the same speed with 16 to 48 (an earlier version
  of this document claimed otherwise).
- The bank rule explains only a part of the spread of edge (234 to 284 fps with random registers, correlation 0.33).
  There must be another rule for texture reads.
- Fewer system calls would not help: 100 extra ones per submission don't make cube or clear slower.

## Where to continue (written 2026-12-28, before the work moved to the OS)

What is known to limit each group of scenes, and the ideas that weren't tried yet, most promising first.

0. **OpenGL through Zink was never measured before 2026-12-28**, all benchmarks used Vulkan. Zink enables Vulkan features that
   sent every program down slow paths. Fixed: robust buffer access is now per pipeline and 2D textures aren't sampled as 3D
   (Mesa 0031); uniforms that switch off parts of a shader are inlined (0032). EmulationStation's frame 34.5 -> 10.4 ms, sway's GPU
   time halved, scrolling 29 -> 59 fps. Checks against the previous driver: 156/156 images, 60/60 blends, 16 meshes identical.
   Ideas: `image2DViewOf3D` still slows down storage images; a `discard` or branch that a uniform turns off could be skipped in
   the driver itself, for Vulkan programs too (one full screen quad: 13 ms with it, about 3 ms without); GL benchmarks against stock.
1. **Texture reads with an explicit level: done for constants and plain uniforms** (Mesa 0030). A level per pixel (`pplod`)
   makes a read 2.5 times slower. SMP has an input for one level for all pixels (`s3`). Rules found by testing: it only works
   from a **shared register**; temps give wrong levels and constant registers read as 0. Without `pplod` and without `s3` the
   level is silently ignored. ms per 1280x720 layer, before and after: `textureLod` 3.86 / 1.51, `texelFetch` 3.89 / 2.72,
   `textureGather` with 7 levels 10.6 / 2.5. Test with `tools/gpu/lodcmp.sh`, also with `PCO_DEBUG=no_imm_push` and
   `no_ubo_push`: a texture with a single level hides all of these mistakes.
2. **`textureGrad`** 3.86 ms, stock 2.7. Gradients that are the same for all pixels could be turned into one level.
   Constants for the gradients take 4 groups to copy into temps.
3. **Levels computed from uniforms** (`v[4].x * 2.0 + 0.3`) still go per pixel. The calculation could run once per draw, which
   would also help "math on uniforms only" below.
4. **Anisotropic filtering:** the texture unit takes twice the samples as soon as a pixel is stretched at all (ratio 1.1 costs as
   much as 3.0: 11.4 instead of 3.9 ms per layer). Stock pays the same in that test, but not in vkmark's texture scene.
   Unknown why. An option that caps the level at 2x, as stock does, would gain about 1% there.
5. **Idle time between jobs** (clear, vertex, cube, 0.02-0.03 ms per frame): the firmware needs 0.1-0.2 ms between pixel jobs.
   `pvr_wait_for_prev_submits` in `pvr_arch_queue.c` submits extra null jobs and syncs, not measured yet. Stock runs an older
   firmware (its 4.9 kernel driver 1.19), so part of this may not be reachable with the public one.
6. **phong, blinn-phong-inf, gouraud:** every main group costs 0.164 ms per full-screen layer. Ideas: take the factor of a
   normalisation out of dot products, order instructions by dependency distance when they tie, cheaper varyings (the first one
   costs 0.23 ms per frame in the mesh scenes, each further component 0.04).
7. **CPU:** the clock gains 0-1.5% between 1464 and 2000 MHz, so it's not worth more work for the benchmark.

Rules for measuring: 10 s per scene (the scenes rotate, 2 s runs differ by 5%), one run at a time, note fan and temperature,
compare really drawn frames (`tools/gpu/fpsreal.sh`), not vkmark's score.

## To check next

- [x] CPU time of the driver in a real game: see "CPU cost of a draw and of a render pass". That game is limited by the GPU now.
- [ ] Small constant uploads per draw (sample locations, blend constants, front face, dynamic buffers): each is an allocation of
      its own. Submitting 50 passes takes 2.8 ms.
- [ ] Timestamp queries: the driver reports none (`timestampValidBits = 0`), games can't measure the GPU.
- [x] Uniform buffers in shared registers. [x] Tile buffer copies. [x] Fences. [x] F16 blending.
- [x] What still makes phong and blur slow: number of groups, see "Where to continue".
- [ ] Texture results as 16-bit floats, so that they need no packing before blending.
- [x] Blend modes on the slow path: alpha kept or not written, `ONE_MINUS_DST_COLOR` (0042). Left: `DST_COLOR`+`ONE_MINUS_SRC_ALPHA`
      with alpha written, constant alpha.
- [x] Load each constant once. [x] Overlap of vertex and pixel work.
- [x] Images on an sRGB target: 48/48 identical to the original driver.
- [x] Development probe hooks removed, patches exported, final build rechecked.
- [ ] Constants loaded per draw in compute shaders with complex control flow: no dedicated test yet.
- [x] Boot a kernel with 0101 to 0104 built in.
- [x] **Screen stays black after some boots** (fixed by Linux 0111, see os-knulli.md): the panel ID read fails with -5 (EIO) and the driver picks the
      init sequence of the wrong controller. 0102 retries 5 times, 20 ms apart, and that was **not enough** on the
      first boot of 7.3.4-00104 (all 5 failed). Not understood yet. A reboot fixed it once before. Ideas: print the RX register to see what
      the panel answers, reset the panel again before a retry (but the ER68576 stays dark after a second reset
      without a power cycle), or fall back to the ER68576 sequence on this board.
- [x] Full vkmark run with Mesa 0012 and Linux 0103/0104.
- [x] Why a pixel job is 0.1 ms slower when others are queued (19, 23).
- [ ] vkmark's plain `texture` scene uses 16x anisotropic filtering; `anisotropy=0` has to be given for the plain one.
- [ ] Pixel merging with multisampling, fragment atomics and occlusion queries.
- [ ] Math on uniforms only (light * material) once per draw instead of per pixel.
- [ ] Hardware clear instead of a clear shader for render passes: a prototype gave +1-2%. Not kept: it is unclear
      whether a partial render keeps its contents with the background object's tag disabled.
- [ ] 16-bit math where a shader allows it (`RelaxedPrecision`). Likely what stock does in blur (not
      checked), but vkmark's shaders don't ask for it, so it would not be correct to do it there.
- [ ] edge with 8 temps instead of 13 (hard).
- [ ] Which registers make texture reads slow (the bank rule for SMP is unknown).
- [x] Compare and select in one group.
- [ ] Per-frame overhead: empty pass 0.52 ms vs about 0 on stock.

- [ ] Per frame still missing to match stock, in really drawn frames: anisotropy=16 0.07 ms, clear and vertex 0.03, gouraud 0.02,
      cube 0.02, blinn-phong-inf 0.01. clear, vertex and cube: the GPU is idle between jobs (firmware).
- [ ] Anisotropic filtering: find out why turning it on costs 5% (stock 1%) in vkmark's texture scene, even at 2x.

- [ ] `pvr_power_get returned error -22, attempting recovery` appeared twice in the kernel log on 2026-12-28 while three
      test programs ran at once (GPU at 702 MHz, about the time a test build of the compiler was aborting in a loop). The
      driver recovered. Repeating the load gave no new error. Cause unknown, also whether it happened at 696 MHz.

## Failed or dropped

- Explicit levels, first tries: leaving out `pplod` only (level ignored), `s3` from any register (wrong for constants), `s3`
  from temps (wrong), registers given out while lowering textures (a second constant overwrote a descriptor).
- Check the free space on the card before comparing images (`cmpfs.sh` needs 570 MB for 2x156 images). When it was full, files
  were cut short and results were wrong in both directions.

- No effect on speed: huge pages for GPU memory, bypassing the system level cache for big buffers, image stride,
  `ISP_CTL` differences to stock. The DRAM arbiter (NSI) registers hold the values U-Boot sets.

- First version of the F16SOP pass was fast but **wrong**: the source colour was always 0. Mesa emits
  an unused "upper source" byte in every group, which these F16SOP forms do not have, so the result
  went to the wrong register. The image comparison caught it.
- F16 blending returned 0 or 255 for some pixels in two blend modes: a disabled term is still computed
  as `V * 0`, which is NaN for some bit patterns. Fixed by selecting zero for V. 30 blend images pass.
- Grouping texture reads: waits 16 -> 5 and groups 82 -> 71 in blur, but no speed gain. Dropped.
- **A complex operation (rcp, rsqrt, log, exp) and a MAD in one group**, as the manual allows on some cores. In
  phase 1 the complex result never arrives, in phase 0 the MAD result is garbage. This core seems to use the same
  multipliers for both. Dropped.
- Merging interpolations of several varyings into one instruction: no gain (phong 305 vs 305).
- Firmware contexts and render target data cached for the firmware processor: under 1% (cube 816 -> 822, within
  noise), and stale cache lines would have to be ruled out.
- Tiles in flight (`ISP_CTL.PIPE_NUM` 0-15): no effect at all.
- CPU governor `performance`: 1-4 % more fps. Not worth the heat, left at `schedutil`.
- Random opcode search for U8MAD (4500 probes) found nothing: the last two extension flags were never
  set together. Some random probes caused GPU page faults (compute); the kernel recovered every time.

## God of War: Chains of Olympus recomp as a benchmark

First fight, scripted input, CPU at most 1608 MHz, frames with 850 to 960 draws, one run each (2026-12-29):

| Build | fps | render thread | CPU clock, temperature |
|---|---|---|---|
| no profile | 29.4 | 49.8 ms | 1476 MHz, 80 C |
| profile-guided, no vertex copy for draws into aliased targets | 35.2 | 43.0 ms | 1412 MHz, 82 C |
| the same, 0xFF padding in display lists stepped over | 35.3 | 42.9 ms | 1354 MHz, 85 C |

- The profile and the vertex copy were not measured apart. The padding (about 10,000 words a frame, Ghost of Sparta has it
  too) made no clear difference: the third run was hotter and slower clocked.
- Limit now: the GPU is about 99% busy in the fight (80% before), and the CPU throttles above 80 C.
- Passes (OLYMPUS_TRACE_PASSES): 15 a frame, 8 of them the bloom chain at 449x137; the 7 copies are 64x64 shadow maps.
- GPU vertex decode not tried here: upstream measured it slower on a phone.
- Not checked: sound, saving, pause screen, later levels, PPSSPP for comparison.

## Tools

- `tools/gpu/vkfs.c`: times a full-screen pass with any fragment shader and dumps the image, used to
  compare two driver builds bit by bit.
- `tools/gpu/perfcnt.c`: GPU hardware counters from /dev/mem (`fixed <ms>`, `sweep <ms> [block]`). Needs
  `echo on > /sys/bus/platform/devices/1800000.gpu/power/control`.
- `tools/gpu/vkclr.c`: time per clear on the transfer queue, by size, image count and batch.
- `tools/gpu/vkpass.c`: cost of a full-screen pass. vkmark 2025.01 headless for whole scenes.
- `tools/gpu/vkdep.c`: dependencies between submissions, fragment -> vertex.
- The patched kernel driver as a module, without touching the boot kernel (only until the next reboot):
  `sh /root/gpudrv.sh dev /root/powervr_dev.ko` on the console, `sh /root/gpudrv.sh orig` to go back.
- `tools/gpu/lodcmp.sh`, `vkfs mips=<n>`: explicit texture levels. `tools/gpu/aniso.frag`, `vkfs aniso=<n>`: anisotropic
  filtering. `tools/cpustress.sh`: CPU stability at a fixed speed.
- `tools/gpu/vklink.c` (`link.vert`, `link.frag`): uniforms that are only synchronised for the fragment shader.
- `tools/gpu/blmax.sh`: largest difference of blended images. Comparison images need about 280 MB per driver in the
  chroot's `/tmp`: delete them, a full card makes tests fail with MISSING.
- `tools/gpu/pmcmp.sh`, `blcmp.sh`: compare mesh and blend images of two drivers. `vkfs mesh=<cols>x<rows>` draws an
  indexed grid (shaders `mesh.vert`, `m_*.frag`).
- `tools/gpu/fwtrace.sh`, `fwtrace_jobs.py`: firmware trace of a vkmark scene, and when each job was kicked, unblocked
  and started.
- `PCO_DEBUG=no_pair` turns pairing off, `no_ubo_push`, `no_pixout`, `no_sop` the other changes.
- `tools/gpu/vkarea.c`, `smallpass.sh`: passes over a part of an image, with depth load and store options and a firmware trace of each.
- `tools/gpu/vksplit.c` (`split.vert`): renders that run out of geometry memory. Needs a driver built with a small limit.
- `tools/gpu/vkrot.c`: finds out in which orientation the tile writer put a picture in memory.
- `tools/gpu/bench.sh`: vkpass and vkmark's default list with the installed driver, result in `/tmp/bench.log`.
