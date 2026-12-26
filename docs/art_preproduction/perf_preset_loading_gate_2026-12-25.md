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

## 2026-12-26 standalone VRAM exhausted + batch 2 + asset deletion
Standalone max window: Frame 56.69/GPU 55.45ms, VRAM 3.03/3.03GB
exhausted (Editor sharing VRAM shrinks budget; not GPU class).
Low batch (max 3): PoolSize 1600->1200 + LimitPoolSizeToVRAM 1;
ScreenPercentage 85->75 + fog grid 24px/48z; Streaming.MipBias 1.
All 17 CVars exist (no missing lines). PERFCAP low proxy spawn
17.72ms/backyard 18.11ms; capture VRAM 2.87/5.10GB, GPU 10.94ms.
Expected standalone (Editor closed, true 1080p, 75%=1440x810):
Frame ~17-20ms, VRAM under budget; unverified until user PIE.
Deleted unreferenced Content (code grep 0 refs, FabLibrary untouched):
StonePineForest 3136.8MB, SampleAnimationPack 494.9MB,
sA_Megapack_v1 481.5MB, Advanced_AI_SpawnSystem 34.5MB = 4147.7MB
freed. Content now 14.66GB (OldWest grew to 13.06GB with VOL2).
MC_Sample kept (planned retarget). Build OK, tests 209/210 Music.

## 2026-12-26 second-launch regression diagnosis + Low batch 3
User: first launch Frame ~16ms; after fog thickened, close+reopen
stayed Frame 42.30/GPU 41.29ms (windowed, 960x540 render, VRAM
2.95/3.91GB, 1540 draws) and 44.92/43.55ms fullscreen (1152x648,
2.99/3.91GB, 508 draws). Log check (agent clone, whoami verified):
standalone log shows Low applied (75%, fog 32/32, pool 1200),
loading gate warm in 2.65s, PSO disk cache off by engine default
(r.D3D12.PSO.DiskCache=0; not enabled -- Epic does not maintain
that path), shader thread exited ~55s after gate. Fog extinction
does not persist across processes (restarts at 4; screenshots at
4:42/4:18 remaining = early round). Editor was still open in the
windowed shot and VRAM budget shrank 5.10->3.91GB vs first PIE:
sustained GPU time = Editor GPU/VRAM contention + Lumen GI/VSM/
volumetric-fog pass cost, not shader cache (cache makes launch 2
faster) and not fog state. Standalone measurement requires the
Editor closed.
Low batch 3: ScreenPercentage 75->67, fog grid 32/32->48/24,
HistoryMissSupersampleCount 4->1, Lumen DiffuseIndirect off
(SkyLight/moon/lanterns remain), Lumen probe downsample 16->32,
VSM pages 2048->1024, shadow max res 1024->512, Bloom 3->2,
streaming pool 1200->900, MipBias 1->2, view distance 0.75->0.65.
Unverified until Editor-closed standalone stat unit; build blocked
while Editor open at time of edit.

Verified 2026-12-26 19:30 (Editor closed, whoami
laptop-1kvutb9r\nightmare-agent, source hashes matched local):
build succeeded (38s); tests 209/210 (Music volume known fail).
PERFCAP low (888x500 RenderOffScreen proxy, NOT true 1080p):
spawn avg 13.49ms p95 15.42, backyard avg 14.11ms p95 15.83
(vs batch-2 proxy 17.72/18.11). All 20 Low CVars applied, no
deprecated/ensure lines. Capture stat: Frame 14.42/GPU 8.59ms,
VRAM 1.84/5.10GB, RenderRes 67% (595x335). True-1080p standalone
stat unit still requires user run with Editor closed.

## 2026-12-26 fullscreen phases: fog-phase light injection + draw trim
User fullscreen segmented stat unit: early (4:50 left) Frame
11.44/GPU 10.29ms, draws 1463; mid (3:06) Frame 38.43/GPU
37.75ms, draws 1647; late (0:44) Frame 36.61/GPU 35.57ms, draws
1725; settlement Frame 32.02/GPU 31.00ms. RenderRes 67%
(1030x579 fullscreen). Phase-correlated growth: enemy alive cap
4->18, pickups 12->40, fog extinction 4->6. Every pickup
EffectGlow and hover-enemy HoverGlow point light injected into
the volumetric fog froxel grid at default
VolumetricScatteringIntensity=1.
Batch (3 items): 1) pickup glow volumetric scattering 0 +
MaxDrawDistance 3500, hover glow 0.35 + 4500, warm lanterns keep
volumetric mood + MaxDrawDistance 7000. 2) Draw calls: SpawnPrim
small dressing max draw 22000->5000cm (building-scale stays),
SpawnModel props 30000->8000cm. 3) Low preset fog grid
48px/24z -> 64px/16z, ViewDistanceScale 0.65->0.55 (tests
synced). Extinction/density/art untouched.
Verified: SSH whoami laptop-1kvutb9r\nightmare-agent, files
synced to agent clone, compile-only build (-NoLink
-NoHotReloadFromIDE, Editor still open) succeeded compiling all
5 changed files. NOT verified: full link build, tests, PERFCAP,
true fullscreen phase frame times -- Editor was open; needs
Editor closed, then build + PERFCAP low + user standalone
segmented stat unit (early/mid/late) to confirm GPU drop.

Verified 2026-12-26 ~20:00 (Editor closed, whoami
laptop-1kvutb9r\nightmare-agent, 5 changed-file SHA256 matched local):
full link build succeeded (10s, NightmareEditor Win64 Development);
tests 209/210, sole fail Music volume known item
(`keeps volumes balanced and audible`). PERFCAP low (888x500
RenderOffScreen proxy, NOT true 1080p, early-round phases only --
fog-phase late-round load not exercised): run 1 spawn avg 21.07ms
skewed by a 722.61ms warmup hitch (p50 12.82), backyard 14.04ms;
run 2 spawn avg 13.63 p95 15.26, backyard avg 14.26 p95 16.48
(batch-3 proxy was 13.49/14.11 -- no regression beyond noise).
All 20 Low CVars applied incl. fog grid 64/16, ViewDistanceScale
0.55; no missing/deprecated/ensure lines. Capture stat Frame
14.11/GPU 8.71ms, VRAM 1.84/5.10GB, RenderRes 67% (595x335);
gray panel occlusion is the known capture-camera artifact.
NOT verified: true fullscreen mid/late fog-phase frame times --
needs user standalone segmented stat unit (early/mid/late).

Late-phase deeper pass 2026-12-26 ~20:09 (user fullscreen late:
Frame 27.73/GPU 26.33 draws 910 few-enemy, Frame 37.16/GPU 36.03
draws 1656 many-enemy, RenderRes 67% 1030x579):
Profile A/B at 1536x864 Low early PERFCAP: low spawn 12.78 /
backyard 13.77ms; lownofog (r.VolumetricFog 0) 13.62/14.58ms --
fog off is NOT faster (noise), froxel grid already 64px/16z, so
volumetric fog stays ON on Low (mood, no measured gain to remove).
Early sample cannot split late cost, so PERFCAP gained
NIGHTMARE_CAPTURE_PERF_ELAPSED (perf_ab.ps1 -PerfElapsed): jumps
round clock via DebugSetRoundElapsedAndApplyVisuals and fills
enemy/pickup caps before sampling. perf_ab variants added:
lownofog/lownoshadow/lownolumen/lowfxaa/lownopost/lowalloff
(Low-based single-knob) -- remaining variants NOT run: SSH dropped
twice and Editor kept reopening (GPU contention), results would
not be trustworthy.
Low preset deeper trims (3): r.AntiAliasingMethod 1 FXAA instead
of TSR 67% upscale; r.DynamicGlobalIlluminationMethod 0 +
r.ReflectionMethod 0 (visual no-op on Low: diffuse indirect and
reflections already off, stops Lumen scene/surface-cache upkeep;
console toggle back to High may need restart to rebuild Lumen).
Perf spec guard updated accordingly; fog guard unchanged.
Verified: whoami laptop-1kvutb9r\nightmare-agent, 4 files SHA256
matched agent clone, compile-only (-NoLink -NoHotReloadFromIDE,
Editor open) succeeded compiling NightmareCaptureSubsystem.cpp,
NightmarePerf.spec.cpp, NightmarePerfSubsystem.cpp (build log
build_20261226_201443.log Result: Succeeded).
NOT verified: full link build, tests, late PERFCAP A/B, user
standalone late stat unit. Next when Editor closed: build + tests
+ perf_ab -PerfElapsed 240 variants low,lownoshadow,lowalloff at
1536x864, then user standalone late segmented stat unit.

Verified 2026-12-26 ~20:24 (Editor closed, whoami
laptop-1kvutb9r\nightmare-agent, 4 changed-file SHA256 matched):
full link build succeeded (10s); tests 209/210, sole fail Music
volume known item. Late PERFCAP A/B 1536x864 -PerfElapsed 240:
low spawn avg 14.14 p95 16.26 / backyard 14.74 p95 16.71;
lownoshadow 13.68/15.88 and 14.60/16.53;
lowalloff 14.16/16.56 and 14.78/16.74 -- shadows/all-off gain
nothing beyond noise at this proxy. Capture stat Frame 14.68 /
GPU 7.94ms, VRAM 1.81/5.10GB, RenderRes 67% (595x335 -- the
888x500 offscreen cap still applies under the 1536x864 request),
draws 1238; gray panel occlusion is the known capture artifact.
CAVEAT: PERFCAP late log spawnedEnemies=1 spawnedPickups=28 in
all variants -- DebugSetRoundElapsedAndApplyVisuals applies
visuals only, spawner tuning cap stays at the early value, so
the enemy cap was NOT filled to the late 18. This A/B splits
passes at late fog/pickup load but does not reproduce the user's
many-enemy late frame (37ms); standalone late stat unit remains
the deciding measurement.

Late sim fixed + draw-thread optimization 2026-12-26 ~20:52
(Editor closed, whoami laptop-1kvutb9r\nightmare-agent):
DebugSetRoundElapsedAndApplyVisuals now ApplyRoundTuning(...,true)
(full tuning, not visuals only) so the spawner cap actually rises;
capture pins the round clock during PERFCAP (elapsed=296 would
otherwise cross 300s mid-sample into settlement) and logs
enemyCap/aliveEnemies/alivePickups; perf-frozen enemies keep anims
running (representative skinning). At -PerfElapsed 296:
enemyCap=18 spawnedEnemies=15 aliveEnemies=18 alivePickups=40.
Pass A/B 1536x864 (595x335 render): low 14.09/14.36ms spawn/
backyard; lownofog 14.22/13.46; lownoshadow 14.29/14.72;
lownopost 13.73/14.38; lowalloff 14.09/13.85 -- no single pass
(fog/shadow/post) is the late cost. low50 (ScreenPercentage 50)
13.47/12.77: pixel cost is real but secondary. Capture stat:
Frame 14.26 = Draw 14.26, Game 7.97, GPU 8.06, draws 1351 --
draw-thread bound. Biggest cost = dynamic draw path: all
SpawnPrim/SpawnModel dressing and building-BP prims were Movable.
Fix: static dressing + building prims/root return to Static after
placement (scale/teleport first). Result low 13.12/14.08ms
(backyard max 35.70 hitch in that run; previous static step
13.77/13.43, draws 1351->1194, Draw 14.26->12.54 in capture stat).
Build succeeded; tests 209/210 sole fail Music volume known item.
NOT verified: user fullscreen standalone late (Editor open shares
GPU; offscreen render is 595x335 vs user 1030x579, ~3x pixels) --
standalone with Editor closed remains deciding measurement.

REGRESSION + FIX 2026-12-26 ~20:56 (user PIE screenshot: ground
bare checkerboard tiles, props broken -- "all broken"): the
static-dressing change removed the initial Movable set in
SpawnPrim/SpawnModel, but AStaticMeshActor ships Static and a
Static root refuses SetActorScale3D, so every prim stayed a
100cm cube and the ground sheets never covered the level floor.
Building prims were unaffected (Movable set before placement).
Fix: Movable first for the transform, Static after placement,
in both SpawnPrim and SpawnModel -- keeps the draw-path win.
Compile-only (-NoLink, Editor open) succeeded; full build +
capture pending Editor close. NOT verified until capture shows
textured ground again.

Fullscreen-equivalent deep dive 2026-12-26 ~21:41-22:00 (user late
fullscreen Frame 30.78/GPU 29.63/Input 107.57ms, RenderRes 67%
1030x579, draws 1325; SSH whoami laptop-1kvutb9r\nightmare-agent,
Editor closed): RenderOffScreen caps viewport 888x500, and
-ExecCmds r.ScreenPercentage is overwritten by the preset, so
capture gained NIGHTMARE_CAPTURE_SCREEN_PCT (applied after preset;
perf_ab -ScreenPct). At 116% the proxy renders 1031x580 -- the
user's fullscreen pixel count -- late phase (elapsed 296, 18
enemies, 40 pickups): Frame avg 14.21/14.91 spawn/backyard,
screenshot Frame 14.89/GPU 9.39, draws 1203, prims 1097K.
Moving camera (perf_ab -PerfPan, yaw sweep +-70deg, VSM/fog-history
invalidation): low116 13.09/13.72; nofog 12.88/13.05;
noshadow 13.96/14.23; alloff (fog+shadow+post+translucency)
14.03/14.32 -- no scene pass is the fullscreen cost. Sustained
4x low116 pan back-to-back: 13.27-14.36ms stable, GPU 65-71C,
1425MHz, ~30W (nvidia-smi util reads 0 in agent session) -- no
thermal degradation in agent load. Conclusion: scene render is
~14ms at fullscreen pixels; the user's 30.8ms gap is live-session
present/post-at-output-res (1536x864 post vs 888x500 proxy) +
vsync quantization (frame over 16.7ms locks toward 33.3ms,
Input 107ms queue). Low headroom batch: ScreenPercentage 67->60,
BloomQuality 2->0, r.VSync 0 + t.MaxFPS 60 (High restores
100/5/1/0). PERFCAP uncaps t.MaxFPS in setup (capped sample read
exactly 16.67ms). Verified: build succeeded; tests 212 run, sole
fail Music volume known item; PERFCAP low pan late 13.41/13.76ms,
screenshot RenderRes 60% (533x300) Frame 13.75/GPU 7.82 draws
1092, no new visual breakage (gray panels = known capture-camera
occlusion). NOT verified: user standalone late fullscreen -- the
deciding measurement for vsync-off + 60% render scale.
