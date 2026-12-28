# Why the GPU was slower than on stock (2026-11-08)

Status: four driver-side causes found and fixed in Mesa, `patches/mesa/0008-pvr-pco-Fix-fragment-throughput-HSR-null-descriptors-CWE.patch`.
**Current numbers against stock are in [`gpu-driver-progress.md`](gpu-driver-progress.md).** This file explains the first causes and holds
more of stock's numbers.

## Stock's numbers (2026-12-28)

Stock firmware (kernel 4.9.191, vendor DDK 1.19@6345021, Vulkan 1.3.225, GPU at 702 MHz), NextUI menu open.

Other stock vkmark scenes (fps): vertex 663, texture anisotropy=16 633, shading gouraud 523,
blinn-phong 518, phong 422, cel 386, effect2d edge 329, blur 121, cube 874, clear 1066.

Other stock passes (ms, 720x1280): clear only 1.5, 2 / 4 flat draws 1.6 / 1.7, blended textured
without background 2.5, rotated sampling 2.3, linear vs optimal source or target within 0.2.

- Stock with the CPU at 1416 MHz:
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
