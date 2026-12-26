# Menu loading gate + 1080p low-spec preset (2026-12-25 general batch)

User constraints honoured: **all assets kept** (dev in progress, no
deletion/trimming anywhere in this batch); implemented in **new files
only** because a concurrent fix batch was editing
ArtSubsystem/HUD/MainMenu/FlowPlayerController — no hooks in those
files, a `UGameInstanceSubsystem` self-registers.

New files:
- `Source/Nightmare/NightmarePerfSubsystem.h/.cpp` — preset + gate logic
- `Source/Nightmare/NightmareLoadingGateWidget.h/.cpp` — gothic veil UI
- `Source/Nightmare/Tests/NightmarePerf.spec.cpp` — preset table / auto
  heuristic / name parsing specs

## 1) Menu loading gate

First menu of the session only. A near-opaque gothic veil (NIGHTMARE
title, hairline, brass progress bar, status line, percent; z-order 500,
above menu 100 / popup 200, hit-test visible so menu clicks cannot land
underneath) stays up until all of these settle:

1. Shader compile jobs (`GShaderCompilingManager`) reach 0 — the
   "Preparing Shaders" hitch from the menu perf audit.
2. PSO precache (`FShaderPipelineCache::NumPrecompilesRemaining`) 0.
3. Texture streaming (`IStreamingManager::StreamAllResources`, 30ms
   budget per tick behind the veil) reports settled.
4. Minimum display 2.0s so it reads as intentional, not a flash.

Hard cap 20s: the veil always lifts, logging `LOADINGGATE cap hit ...`
with the remaining counts. Normal exit logs
`LOADINGGATE done reason=warm elapsed=...`. Progress is monotonic
(never runs backwards if a new shader batch appears).

Skipped (logs `LOADINGGATE skipped`) for `-NightmareCapture`,
`-NightmareAcceptance`, NullRHI/headless, dedicated server, or
`-NightmareNoLoadingGate`. Return-to-menu after a round does not
re-show it (shaders already warm).

Not done (needs a hook in the contested FlowPlayerController, left for
a later batch): menu-phase render caps (volumetric fog off / reduced
postprocess while sitting in the menu, restored on start).

## 2) Scalable low-spec preset (1080p)

Toggle:
- Console: `NightmarePerfPreset low|high|auto` (applies immediately,
  persists to `GameUserSettings.ini [NightmarePerf] Preset`;
  no argument prints current).
- Command line: `-NightmarePerf=low|high|auto` (not persisted;
  PERFCAP A/B and support override).
- Default: saved choice if present, else **auto** — integrated GPUs,
  GTX 10xx/16xx, RTX 3050/3060 (incl. Laptop, the dev-machine class),
  RX 5500/5600/6400/6500, AMD APU -> **Low**; anything else -> **High**
  so a strong desktop keeps the full look untouched.

Values (renderer CVars only; fog density/extinction, Lumen GI method
and all art direction untouched; High = engine defaults, exact restore):

| CVar | Low | High |
|---|---|---|
| r.ScreenPercentage | 85 | 100 |
| r.VolumetricFog.GridPixelSize | 16 | 8 |
| r.VolumetricFog.GridSizeZ | 64 | 128 |
| r.Lumen.Reflections.Allow | 0 | 1 |
| r.Lumen.ScreenProbeGather.DownsampleFactor | 16 | 8 |
| r.Shadow.Virtual.MaxPhysicalPages | 2048 | 4096 |
| r.Shadow.MaxResolution | 1024 | 2048 |
| r.BloomQuality | 3 | 5 |
| r.MotionBlurQuality | 0 | 4 |
| r.DepthOfFieldQuality | 0 | 2 |

Rationale: keep Lumen GI + volumetric fog (the mood) but make each
cheaper — 85% render scale at 1080p, ~1/8 the fog froxels, Lumen
reflection gather off (GI stays), halved VSM page pool. Every applied
value logs `PERFPRESET <cvar>=<value>`; a CVar missing on this engine
build logs `PERFPRESET missing cvar ...` instead of pretending.

## Measurements

`Scripts/perf_ab.ps1` PERFCAP A/B, RTX 3060 Laptop, requested
1920x1080 — **but RenderOffScreen caps the viewport at 888x500**
(screenshot size in every log), so these are relative A/B numbers at
888x500, NOT true-1080p frame times. GPU-knob effects will be larger
at real 1080p; the ~18ms floor here matches the earlier audit's
draw-thread/CPU-bound diagnosis (831 draws), which no GPU preset fixes.

| Variant | spawn avg/p95/max ms | backyard avg/p95/max ms |
|---|---|---|
| high | 18.08 / 21.53 / 49.86 (55.3 fps) | 19.18 / 22.59 / 40.31 (52.1 fps) |
| low | 17.95 / 21.02 / 28.47 (55.7 fps) | 17.85 / 20.69 / 23.04 (56.0 fps) |
| high, Lumen GI+refl off | 18.17 / 20.77 / 23.83 | 19.04 / 21.44 / 25.73 |
| high, sg.ShadowQuality 0 | 18.09 / 21.35 / 22.95 | 18.60 / 21.15 / 24.03 |
| high, volumetric fog off | 18.44 / 21.24 / 26.50 | 18.61 / 20.89 / 23.06 (first attempt GPU-crashed, CubemapCapture flake) |

Reading: Low improves backyard avg -1.33ms / p95 -1.90ms and cuts
worst-frame spikes roughly in half at 888x500; single-knob Lumen-off
and shadow-off barely move avg, confirming the frame is not primarily
GPU-pass-bound at this resolution. All 10 preset CVars exist on this
engine build (no `missing cvar` lines); adapter correctly read as
"NVIDIA GeForce RTX 3060 Laptop GPU" (auto would pick Low).
Logs: agent `Saved/LoopEngineering/perfab_*_1920x1080.log` (+ PNGs).

## Unverified

- True 1080p PIE frame time / gate feel on the user's screen (needs
  his PIE; offscreen PERFCAP is a proxy).
- Whether `r.Shadow.Virtual.MaxPhysicalPages` fully applies when
  toggled mid-session vs next launch (applied at startup here, so the
  default path is fine; console toggle of that one knob may need a
  restart to take full effect).
- Packaged-build behaviour (cooked shaders make gate stage 1 ~instant;
  PSO precache depends on packaging settings).

## 2026-12-26 stat unit analysis + Low trims

User PIE stat unit: Frame 16.67ms, Game 8.73, Draw 8.45, GPU 14.59,
VRAM 4.64/5.10GB, RenderRes 85% (946x687), Draws 1038, Prims 907K.
Reading: Low preset already active (85%); 946x687 is 85% of the PIE
viewport (~1113x808), NOT true 1080p (true 1080p Low = 1632x918,
~2.3x the pixels, GPU will be the wall). Frame 16.67 = vsync-capped
60fps with GPU 14.59 close behind; VRAM at 91% of budget is the
spike risk; 1038 draws is high for the scene size.

Three safe Low-only trims added (High restores prior values):
1. r.Streaming.PoolSize 1600 (High 2000) -- VRAM headroom.
2. r.ViewDistanceScale 0.85 + r.SkeletalMeshLODBias 1 -- draw/LOD,
   fog hides the far field.
3. r.SSR.Quality 0 + r.TranslucencyLightingVolumeDim 32 -- SSR
   fallback is pure cost with Lumen reflections off; coarser
   translucency volume for fog/particles.

Verified: build succeeded, tests 209/210 (Music volume known fail),
PERFCAP low (888x500 proxy) spawn 17.80ms / backyard 18.04ms avg --
within noise of prior Low (17.95/17.85); all 15 CVars exist (no
missing-cvar lines); capture VRAM 2.88/5.10GB. True-1080p gain and
PIE feel unverified -- needs user PIE at 1920x1080 stat unit.
Next lever if true 1080p GPU-bound: ScreenPercentage 85->75 on Low
or dynamic resolution; draw-call merge/HLOD is the bigger project.
