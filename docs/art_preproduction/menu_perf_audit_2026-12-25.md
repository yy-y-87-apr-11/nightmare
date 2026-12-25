# Start-menu performance audit (2026-12-25)

## Verdict
Menu stutter is primarily initialization / loading / shader-and-texture
preparation, not the UMG menu widget. The menu is an overlay on the full
game scene: the art subsystem synchronously spawns the whole western town
(hundreds of LoadObject calls, ISM scatter 1539 instances, decals, lights)
with volumetric fog (extinction 4.0), post-process (grain/vignette/fringe),
SkyLight recapture and Lumen/VSM defaults before/at menu time.

## Evidence (agent clone, nightmare-agent, user always on AC power)
- Menu capture at 8s delay still shows on-screen
  "Preparing Textures (50) / Preparing Shaders (53) /
  Preparing Niagara Systems (1)" — shader compile + texture streaming
  are still running seconds after the menu appears.
  captures/pose_floor_r2/pose_floor_r2_menu.png
- Steady-state scene cost after warmup (1280x720 offscreen PERFCAP):
  spawn avg 19.20ms p95 21.88 max 24.90 (52.1 fps);
  backyard avg 19.50ms p95 22.56 max 25.96 (51.3 fps).
  So rendering is also heavy (~19ms at 720p; true 1080p PIE will be
  worse), but the visible menu hitch is the preparation phase.
- VRAM: user PIE showed "Video memory exhausted" 230-307MB over budget;
  streaming pool is 2000MB on a 6GB RTX 3060 Laptop. GPU crashes during
  captures are D3D12 Aftermath GPUCrash at ~34s (scene load / CubemapCapture
  class), not battery — user is always plugged in; earlier battery
  attribution is corrected.
- Synchronous loads: NightmareArtSubsystem LoadObject/LoadClass throughout
  town construction; no async streaming, no PSO precache, no menu-only
  lightweight level. First PIE in Editor also compiles shaders that a
  cooked build would ship precompiled, so Editor menu stutter overstates
  packaged stutter — but texture streaming/VRAM pressure is real.

## Rebuild options (no rebuild yet — plan first)
A. Keep ZBrush gothic layout objects + current UMG menu; fix perf only:
   - Preload/precache: PSO precache, shader compile at loading screen,
     texture streaming warmup behind a "loading" gate before menu input.
   - Menu camera/lightweight backdrop: hide gameplay actors, disable
     volumetric fog + reduce postprocess while in menu, cap menu render
     scale; restore on start.
   - Cap textures 1K (done for 298 + ground), audit WesterTown rock
     textures (28-47MB each), cooked reference audit (StonePineForest
     3.14GB, OldWest 9.84GB local).
B. Rebuild menu scene with Dekogon VOL1/5/6 curated props (hotel lobby
   vignette) + ZBrush ornaments as frame: better art, but only within a
   hard budget — <=40 referenced meshes, no _NN_ Nanite variants, textures
   capped 1K-2K, demo maps excluded, menu-only sublevel streamed async,
   preload list with progress, VRAM budget <=1.5GB for menu backdrop.
   Dekogon raw pack is 9.84GB/4K textures; unbounded use would worsen
   the exact stutter being fixed.
C. Static/pre-rendered menu backdrop image + UMG: cheapest, zero scene
   cost, loses live fog/parallax.

Recommendation: A first (measure menu frame time separately from scene
PERFCAP, add loading gate + menu render caps), then B as an art batch
inside the stated budget if the user wants the Dekogon lobby menu.
ZBrush layout objects stay either way — they are cheap UMG/Slate draws,
not the bottleneck.

## Unverified
- True 1080p PIE menu frame time; packaged-build shader/PSO behaviour;
  per-pass GPU cost split (volumetric vs Lumen vs VSM) — needs
  stat gpu / GPU profiler capture on AC power.
