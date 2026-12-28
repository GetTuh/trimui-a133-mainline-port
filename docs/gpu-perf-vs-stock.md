# Why the GPU was slower than on stock (2026-11-08)

Status: four driver-side causes found and fixed in Mesa, `patches/mesa/0008-pvr-pco-Fix-fragment-throughput-HSR-null-descriptors-CWE.patch`.
Stock baseline measured on 2026-12-28, see "Comparison with the stock driver".

## Results (old driver -> 0008)

| Workload | old | 0008 |
|---|---|---|
| vkmark 2025.01 headless 1280x720, score | 207 | 267 |
| vkmark `desktop` scene | 81 fps | 216 fps |
| vkmark `texture` scene | 239 fps | 373 fps |
| RetroArch mGBA under rotated cage, Vulkan video driver | 29 fps | 58.5 fps |
| same, glcore (OpenGL via Zink) | 29 fps | 56.5 fps |
| cage composite, GPU time per frame (idle client) | 18.7 ms | 7.3 ms |
| cage fragment shaders, instruction groups | 62 / 83 | 28 / 19 |
| full-screen 720x1280 pass: flat | 4.6 ms | 2.0 ms |
| textured | 9.0 ms | 2.4 ms |
| background + blended textured | 14.6 ms | 6.0 ms |
| 8 overlapping opaque flat draws | 31.1 ms | 2.3 ms |

The panel refreshes at 59.4 Hz, so RetroArch under cage is now at (Vulkan) or near (glcore) full rate.
The RetroArch numbers are from `ra_fps.sh` (whole session incl. warm-up). A 3 s GPU trace in steady state
shows 175 frames per 178 vblanks.

Correctness: `vktest` and `vkmulti` identical ("all frames correct"); RetroArch screenshots (grim) in
Vulkan and glcore mode show the correct picture; no GPU faults in dmesg; vkmark ran clean.
Not done: CTS, other apps (PPSSPP, moonlight, vkcube visual), a real null-descriptor test.

## Comparison with the stock driver (2026-12-28)

Later the same day the open driver got faster (Mesa patch 0011, kernel patch 0101): vkmark 469, desktop
347 fps, texture 551 fps. See `gpu-driver-progress.md` for the current numbers. The comparison below is from
before that.

Stock firmware (kernel 4.9.191, vendor DDK 1.19@6345021, Vulkan 1.3.225, GPU at 702 MHz) on another
TrimUI Smart Pro, with the NextUI menu open. The "old" and "0008" columns are the 2026-11-08 numbers
from above, so they come from a different unit; 0009 and 0010 are not in them.

| Workload | old | 0008 | stock | stock vs 0008 |
|---|---|---|---|---|
| vkmark 2025.01 headless 1280x720, score | 207 | 267 | 554 | 2.1x |
| vkmark `desktop` | 81 fps | 216 fps | 376 fps | 1.7x |
| vkmark `texture` | 239 fps | 373 fps | 640 fps | 1.7x |
| 720x1280 pass: flat | 4.6 ms | 2.0 ms | 1.6 ms | 1.2x |
| textured | 9.0 ms | 2.4 ms | 2.5 ms | same |
| background + blended textured | 14.6 ms | 6.0 ms | 2.6 ms | 2.3x |
| 8 overlapping opaque flat draws | 31.1 ms | 2.3 ms | 1.9 ms | 1.2x |

Other stock vkmark scenes (fps): vertex 663, texture anisotropy=16 633, shading gouraud 523,
blinn-phong 518, phong 422, cel 386, effect2d edge 329, blur 121, cube 874, clear 1066.
Before 0008 the open driver had vertex 262, cube 357, clear 609, blur 37.

Other stock passes (ms, 720x1280): clear only 1.5, 2 / 4 flat draws 1.6 / 1.7, blended textured
without background 2.5, rotated sampling 2.3, linear vs optimal source or target within 0.2.

- Plain texturing is on par. The remaining per-pixel gap is **blending over a background** (2.3x).
- `clear` and `vertex` do little fragment work and are far apart as well (old driver), so part of the
  vkmark gap is probably per-frame or per-job overhead. To be checked.
- CPU clock doesn't explain it: with the CPU at 1416 MHz (below mainline's 1464 MHz) stock still got
  desktop 402, texture 634, cube 903, clear 1068 fps.
- Spread: vkpass medians of 3 rounds within 0.1 ms. vkmark is a single full run; the short runs at
  1416 MHz differ from it by up to 7 %, blur by 22 % (148 fps).

How: `tools/gpu/vkpass.c` built against glibc 2.31 (stock has 2.33), run with
`tests/gpu-matrix/stock/vkpass_matrix.sh`; vkmark with
`tests/gpu-matrix/stock/vkmark-2025.01-headless-stock.patch` (the vendor `libvulkan.so` doesn't export
`vkCreateHeadlessSurfaceEXT`). `vkpass` used to map memory type 0, which isn't host visible on the
vendor driver, and crashed there; it now asks for host-visible memory for the uploads.
No RetroArch or cage numbers: neither is on the stock system.

## The four causes

1. **No hidden surface removal for any app shader.** PCO injected a sample-mask check (`discard_if`)
   into every non-internal fragment shader, and `pco_nir_pfo` always emitted ISP feedback
   (`discard_cond = is_helper_invocation`) -> every draw PUNCH_THROUGH. With
   `early_fragment_tests` it instead guarded the stores by reading back the tile buffer -> TRANSLUCENT.
   Either way no HSR, plus extra instructions. Fix: leave the check out when the multisample state is
   static, 1 sample, mask bit 0 set, no A2C, no sample shading; emit feedback only if the shader can
   demote/terminate. Same for alpha-to-one emulation when statically off. (Zink is covered: pvr lacks
   EDS3 PolygonMode/DepthClampEnable, so Zink bakes the multisample state.)
2. **Null-descriptor branches around every texture sample and UBO load.** Zink requires
   `nullDescriptor`; with it enabled PCO wrapped each access in `if (!is_null)` (test of 4 shared regs
   + if/else). Cost: cage composite 15.6 -> 10.8 ms by itself. Fix: null UBOs point at the
   zero page (16 KiB = maxUniformBufferRange) with size 0, null combined image samplers at a 1x1 zero
   texture with clamp-to-edge; no check for those loads/samples. Queries, fetches, shadow compares,
   SSBOs, storage/separate images keep it (for combined image samplers it tests a marker in sampler
   meta, `PCO_SAMPLER_META_NULL_IMAGE`, ex-RSVD0).
3. **VK_EXT_color_write_enable emulated in the shader.** Zink uses it (dynamic state), so every Zink
   fragment shader read back the tile buffer and selected per channel -> TRANSLUCENT, no HSR. Cost:
   15.6 -> 11.0 ms. Fix: extension no longer exposed (Zink works without it, uses it only for all-on/off).
4. **Zero padding of every sample instruction's data vector.** `smp` data is a vec16 padded with undef
   -> 12-14 zero moves per sample, per pixel. `pco_shrink_vecs` skipped vecs with multi-channel
   sources (the iterated UV); it now drops whole trailing sources. Textured pass 5.8 -> 2.4 ms.

Ruled out / noted on the way: register dumps stock vs mainline (only clock-gating auto vs on and
per-render ISP state differ); GPU clock is 696 MHz; render-target layout (linear vs optimal) irrelevant.
Experiment: hiding `nullDescriptor` entirely -> Zink refuses to start ("Zink requires the nullDescriptor
feature").

## Still open

- Per-pixel UBO loads: wlroots' `alpha` uniform is fetched with `ld` per pixel (4 groups + wait).
  The vendor driver preloads constants into shared registers per draw (PDS). Not fixed.
- Blending over a background: 6.0 ms against 2.6 ms on stock.
- Per-frame overhead in vkmark's light scenes (clear, vertex, cube).

## Deployment / tools

- Build tree: bodenserver `/mnt/ext1/trimui_build/mesa`, persistent container `trimui-mesa`
  (alpine:edge): `docker exec trimui-mesa sh /work/build_mesa.sh`.
- On the device side by side: `/tmp/edge/root/pvr_new.so` via `VK_ICD_FILENAMES=/root/new_icd.json`
  (inside the edge chroot). Installed driver unchanged (md5 d5f96049...). Older test builds
  `pvr_hsr.so`/`pvr_nc.so`/`pvr_nd.so`/`pvr_exp.so` + json can be deleted.
- `tools/gpu/vkpass2.c` (+ `const.frag`, `const_ef.frag`, `flat_ef.frag`): vkpass with depth attachment
  (`depth= dcmp= dwrite=`) and `shader=const|const_ef|flat_ef`.
- Device scripts: `/root/cage_trace.sh <tag> <client>` (cage + 3 s GPU trace, parse with
  `tools/gpu/pvr_job_durations.py`), `/root/ra_fps_null.sh` / `ra_fps_gl.sh` (RetroArch fps, no audio,
  Vulkan / glcore), `/root/shot.sh <name> <video_driver>` (grim screenshot; grim installed in the chroot),
  `/root/vkm.sh` (vkmark).
- Shader dumps: `PCO_DEBUG_PRINT=fs,stats`.
