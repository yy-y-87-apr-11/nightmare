# Blood moon texture candidates (2026-12-25, not replaced)

Current icon: top-centre HUD clock medallion (`NightmareGothicOrnamentWidget`
BloodMoon mode, original procedural drawing: brass tick ring + pale disc +
phase shadow crossing with round progress; also announcement/menu/settlement).
User asked for texture candidates to compare before replacing. Nothing replaced.

| # | Candidate | Preview | License | Fit for HUD clock |
|---|-----------|---------|---------|-------------------|
| 1 | PublicDomainPictures "Blood Moon Red Full Moon" clipart, transparent PNG, human-created | https://www.publicdomainpictures.net/en/view-image.php?image=433837&picture=blood-moon-red-full-moon-moon | CC0, commercial, no attribution | Best drop-in: already red, transparent. Fantasy/clipart style; resolution not stated on page, check on download. |
| 2 | NASA Moon Mosaic (LRO NAC mosaic, PNG 985 KB) | https://science.nasa.gov/resource/moon-mosaic (image: https://assets.science.nasa.gov/dynamicimage/assets/science/psd/earths-moon/outreach-materials/NASA-LRO-Moon-mosaic.png?w=1041&h=1041&fit=clip) | NASA material, generally not copyright-protected unless noted; credit NASA/GSFC/ASU to be safe | Best realistic: pale full moon, tint blood-red in UI material as round progresses, keep brass ring + phase shadow overlay. Needs circular mask. |
| 3 | Wikimedia Commons "Blood Moon (51208268208).jpg", Tekapo Stargazing, 3016x2015 | https://commons.wikimedia.org/wiki/File:Blood_Moon_(51208268208).jpg (thumb: https://thumb.wikimedia.org/wikipedia/commons/thumb/3/3d/Blood_Moon_%2851208268208%29.jpg/960px-Blood_Moon_%2851208268208%29.jpg) | CC BY (attribution required, indicate changes) | Real red eclipse photo; needs crop + circular mask, attribution in credits. |
| 4 | ParticleFX Studio "Blood Moon" animated effect, 512x320, transparent spritesheet/GIF | https://particlefx.studio/effects/blood-moon (poster: https://particlefx.studio/posters/horror-spooky/bloodMoon.webp) | Free, commercial incl. Steam, no credit | Too busy for small clock icon (clouds/bats/embers); possible announcement/menu backdrop only. |
| 5 | Fab / Megascans | — | — | No free standalone blood-moon HUD texture found. Fab "Realistic Moon" is paid ($7.99, excluded). Megascans has no moon-disc icon; moon-surface materials found are paid third-party, not Megascans. Free Fab sky packs with blood-moon presets are sky systems, not HUD textures. |

Recommendation: #2 NASA mosaic tinted red + existing ring/shadow (realistic,
license-clean, phase behaviour unchanged), or #1 CC0 clipart if an already-red
disc is preferred. Awaiting user choice; do not replace yet.

## Ground material verification (same date)

Question: was ground actually changed to WesterTown texture, or still procedural?

Answer: changed in agent clone; procedural is fallback only (fresh clone).

Evidence (SSH whoami=laptop-1kvutb9r\nightmare-agent, read-only):
- `Content/Art/Materials/WesternLocal/` exists with 4 materials dated
  2026-12-25 11:39: M_WesternDirtWorld.uasset (14,008 B),
  M_WesternPathWorld (14,024), M_WesternStreetWorld (14,036),
  M_WesternWoodWorld (14,042).
- Source textures exist: `Content/WesterTown/Textures/Nature/Ground/T_Dust_BC.uasset`
  (10,170,302 B), `T_Dust_N` (3,368,012),
  `Content/WesterTown/Textures/Structure/Tiling/T_FloorPlanks_BC.uasset`
  (8,017,666), `T_FloorPlanks_N` (8,540,125).
- Build log `Saved/LoopEngineering/western_ground_materials.log`:
  `WESTERN GROUND DONE .../M_WesternDirtWorld` (x4) + `WESTERN GROUND ALL DONE`.
- Code `NightmareArtSubsystem.cpp`: loads WesternLocal materials first,
  procedural `M_Ground*World` only if load fails. Note the runtime log line
  `WESTERN ground materials soilWorld=1 ...` prints after fallback, so it
  alone cannot distinguish; the asset files above do.
- Capture: `captures/pose_floor_r2/pose_floor_r2_floor_bright_close.png`
  shows wood-plank texture (boardwalk) and dirt texture, still dark with
  regular plank seams (known, awaiting PIE judgement).
- Materials are gitignored/local-only (Fab textures); a fresh clone without
  WesterTown falls back to procedural ground.
