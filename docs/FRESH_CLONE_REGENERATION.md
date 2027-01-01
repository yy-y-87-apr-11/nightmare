# Fresh-clone regeneration

How to turn a fresh `git clone` of Nightmare into a buildable,
playable, packageable project — and, honestly, which parts cannot be
regenerated from this repository alone.

Last verified against the tree on 2027-01-01
(branch `fix/pie-contract-alignment`).

## 0. Why a plain clone is incomplete

Three different mechanisms keep binaries out of the clone:

1. **Git LFS.** `.gitattributes` routes `*.uasset`, `*.umap`, images,
   audio and fonts through Git LFS. Without `git lfs pull` you get
   pointer files, not assets. Known issue: the
   `yy-y-87-apr-11/nightmare` fork is missing hundreds of LFS objects
   (see `docs/PROGRESS_AND_BACKLOG.md`); if `git lfs pull` reports
   missing objects, the map (`Content/Map/L_Dev.umap`), external
   actors, hand/vein sprites and the three tracked fonts cannot be
   recovered from the fork alone — get them from the original
   repository's LFS store or a known-good local clone. No script in
   this repo can recreate the level.
2. **Licensed Fab/marketplace content** is gitignored on purpose
   (Fab Standard License prohibits standalone redistribution). See
   the table in §3. You must claim/download these with your own Epic
   account; the game falls back to procedural/greybox visuals for
   some of them, but the intended look needs them.
3. **Generated binaries** (cook label, font subset, imported
   materials/audio) are gitignored and rebuilt by the scripts in
   `Scripts/`. Those are the truly "regenerable" parts, §4–§6.

## 1. Prerequisites

- Windows, Unreal Engine **5.8** (`EngineAssociation` in
  `Nightmare.uproject`), VS 2022 Build Tools (MSVC + Windows SDK).
  Details: `docs/SETUP_PHASES.md` phases D–F.
- Git with Git LFS; Python 3 with `numpy`/`Pillow` (sprite/decal/SFX
  generators; `scipy` for `generate_music.py`).
- An Epic account for the Fab assets in §3 (all free at time of
  writing; prices/availability can change).
- Steam client logged in if you want to verify lobby advertisement
  (§7). Development packaging works without it, but Steam
  initialisation cannot be verified there.

Several scripts hardcode the original agent machine's paths
(`D:\DDD\agent\FabLibrary`, `D:\DDD\agent\nightmare`,
`D:\Epic Games\UE_5.8`). On any other machine, edit those constants
at the top of the script before running it. This applies to
`import_fab_enemies.py`, `migrate_western_town.py`,
`run_fablibrary_import.ps1`, `package_minimal.ps1`,
`import_characters.py` and `import_realistic.py`.

## 2. Clone, LFS, local config, first compile

```powershell
git lfs install
git clone <repo-url>
cd nightmare
git lfs pull                 # must finish without missing-object errors
copy ue.local.env.example ue.local.env
# edit ue.local.env: UE_ROOT=<your UE 5.8 root>
.\Scripts\build_and_test.ps1 -SkipTests
```

The first compile must succeed before any editor-Python import script
runs (they load the project module). Keep the Editor closed while
running headless scripts; several abort if `UnrealEditor` is running.

Headless script pattern used throughout (adjust the UE path):

```powershell
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  .\Nightmare.uproject -run=pythonscript `
  -script="Scripts\<name>.py" -unattended -nop4
```

## 3. Licensed local assets (claim/download yourself)

These live only in a local clone (`.gitignore`); never commit them.

| Local path | What it is | How to obtain / restore |
|---|---|---|
| `Content/WesterTown/` | WesternDesertTown buildings/props (Hotel, CommonHouse, …) | Claim the pack on Fab, add it to a scratch UE project, then run `Scripts/migrate_western_town.py` **inside that pack's project** (it migrates a curated subset into Nightmare's `Content/`; fix its `DEST` first) |
| `Content/OldWest/` | Dekogon Old West VOL1/2/5/6 props (crates, coffins, chest, outhouse, …) | Claim on Fab, copy/migrate the referenced meshes+textures into `Content/OldWest/` (only the meshes listed in `Scripts/package_seeds.txt` are referenced; demo maps are not needed) |
| `Content/DirtGrimeFree/`, `Content/Art/Decals/Megascans/` | Dirt/grime + Megascans blood decal sets | Download to a local FabLibrary folder, then `Scripts/run_fablibrary_import.ps1` (bounded copy + `import_fablibrary_decals.py`); fix its `$Src` path |
| `Content/Art/Characters/Fab/` | `Enemy_Entity_from_Spa` (special infected) + `Alien_Apparition` (basic enemy), walk/run FBX | Claim both free Fab listings, download into your FabLibrary, fix `FAB`/`MODELS` paths in `Scripts/import_fab_enemies.py`, run it headless. Missing = zombie fallback visual + `SPECIAL visual fab model missing` log |
| `Content/MC_Sample/` | MC Sample animations (death-fall source clip) | Add the free MC Sample to the project, then `Scripts/retarget_mc_death_clips.py` → `Content/Art/Characters/MCDeathRetargeted/` (also gitignored). Missing = fallback scrub of the GASP land clip |
| `Content/Art/Characters/GASPPrototype/` | Game Animation Sample retargeted locomotion | Add GASP to the project, then the `Scripts/gasp_prototype_stage_*.py` / `gasp_batch3_*.py` stages. Missing = per-branch fallback to legacy clips |
| `Content/Art/Materials/WesternLocal/` | Ground materials sampling WesterTown textures | `Scripts/make_western_ground_materials.py` after WesterTown is in place. Missing = procedural ground fallback |
| `Content/UI/Gothic/` | ZBrush gothic ornament sprites | Optional. Produce bakes with `Tools/ZBrush/`, then `Scripts/make_gothic_relief_sprites.py` + `Scripts/import_gothic_ornament.py`. Missing = procedural line-art fallback |
| `ThirdParty/StableAudio/*.wav` | Menu/gameplay/ending music | Not redistributed. Either supply your own `music_menu.wav` / `music_gameplay.wav` / `music_ending.wav`, or use the procedural generator (§5) and rename its countdown track to `music_ending.wav`. Then `Scripts/import_music.py` |

## 4. CC0 sources (download, then import)

Sources and exact URLs are in `ThirdParty/CC0/SOURCES.md`. The
downloaded files themselves are not tracked (only
`ThirdParty/CC0/SelfMadeDecals/*.png` and three fonts are). Restore
into `ThirdParty/CC0/`:

- ambientCG texture sets `Asphalt025C`, `Concrete034`, `Bricks059`,
  `MetalPlates013`, `PaintedMetal004` (1K JPG) →
  `Scripts/import_cc0_materials.py`
- Poly Haven glTF props under `ThirdParty/CC0/models/` (pickup items
  `medical_box`, `can_rusted`, `lubricant_spray`, rifle
  `bolt_action_rifle_7_62`, dressing props) →
  `Scripts/import_cc0_models.py`, `Scripts/import_weapon.py`
- Character GLBs under `ThirdParty/CC0/characters/`
  (`survivor_suited`, `zombie_ragged`, `zombie_runner`,
  `realistic-zombie-man`, `post-apocalyptic-survivor`, `Zombie_Basic`)
  → `Scripts/import_skeletal_characters.py`,
  `Scripts/import_realistic.py`, `Scripts/import_characters.py`
  (fix hardcoded paths in the last two). Note the survivor GLB has
  local edits (aim/roll clips, walk correction) made by
  `Scripts/prepare_survivor_glb.py`, `add_aim_clips.py`,
  `add_roll_tuck_clip.py`, `add_jump_clip.py` — re-apply them to a
  pristine download or accept the upstream clips.

## 5. Generated assets (scripts only, deterministic)

Run in this order; editor-Python steps use the headless pattern in §2.

```powershell
# Procedural audio sources (plain Python, no Editor)
python Scripts\generate_sfx.py        # -> ThirdParty/CC0/sfx/*.wav
python Scripts\generate_music.py      # optional procedural music (see §3)
python Scripts\generate_selfmade_decals.py   # PNGs already tracked; rerun only to change them
python Scripts\make_observer_hand_sprites.py # PNGs already tracked; rerun only to change them
python Scripts\make_possession_vignette_sheet.py  # if regenerating the vein sheet
```

Then import/build inside the project (headless editor Python):

```text
Scripts/import_sfx.py                      -> /Game/Audio/Sfx
Scripts/import_music.py                    -> /Game/Audio (needs §3 wavs)
Scripts/import_selfmade_decals.py          -> /Game/Art/Decals
Scripts/import_observer_hands.py           -> /Game/UI/ObserverHands
Scripts/import_creeping_veins.py           -> /Game/UI/CreepingVeins
Scripts/import_ground_detail_materials.py  -> /Game/Art/Materials
Scripts/make_bullet_glow_material.py       -> M_BulletGlow (tracked; rerun if missing)
Scripts/make_enemy_debuff_glow_material.py -> M_EnemyDebuffGlow (tracked; rerun if missing)
Scripts/make_possession_vein_ui_materials.py  # after Megascans decals (§3)
Scripts/import_fonts.py                    # after §6 font subset exists
```

## 6. Font subset (no generator script in repo — manual step)

`ThirdParty/Fonts/PirataOne-Regular.ttf`, `Cinzel-Regular.ttf` and
`Cinzel-Bold.ttf` are tracked (LFS). `NotoSerifTC-Subset.ttf` is
gitignored and there is **no subsetting script in the repo**; it was
subset by hand from Noto Serif TC Bold (SIL OFL 1.1) covering the UI
glyphs in use. To recreate it:

1. Download Noto Serif TC Bold from Google Fonts.
2. Subset it to the CJK glyphs used by the UI strings in `Source/`
   (e.g. with `fonttools`: `pyftsubset NotoSerifTC-Bold.otf
   --text-file=<glyph list> --output-file=ThirdParty/Fonts/NotoSerifTC-Subset.ttf`).
   When adding new UI Chinese text, extend the glyph list and rebuild,
   or the new characters render as tofu.
3. `Scripts/package_minimal.ps1` copies all four loose `.ttf` files
   into the package; the game reads them as loose files at runtime,
   so a missing subset means blank Chinese UI text, not a crash.

## 7. Cook label (PAL), build, test, package

The Primary Asset Label `Content/Map/PAL_NightmareCook.uasset` is
gitignored and must be rebuilt **after** all local assets above are
in place, and again whenever referenced assets or plugins change:

```text
Scripts/package_closure_audit.py   -> Saved/package_audit.json (keep closure)
Scripts/package_cap_and_label.py   -> caps referenced textures to 1024,
                                      rebuilds PAL_NightmareCook (AlwaysCook)
```

`package_cap_and_label.py` refuses to save a truncated label if the
asset registry scan looks incomplete; if it aborts, open the project
once in the Editor to rebuild the registry cache, close it, and rerun.

Then verify and package:

```powershell
.\Scripts\build_and_test.ps1        # build + Automation tests (Nightmare.*)
.\Scripts\run_acceptance.ps1        # headless acceptance harness
.\Scripts\package_minimal.ps1 -Config Development   # diagnostic package with log
.\Scripts\package_minimal.ps1 -Config Shipping      # release package, no log
```

Fix the hardcoded `D:\DDD\agent\...` paths in `package_minimal.ps1`
first. Packaging acceptance is per-category asset counts (audio,
OldWest, WesterTown, UI, decals, Fab enemies — any category at 0 is
a failed package, regardless of size or whether it launches), plus
`steam_appid.txt` beside the exe and at the package root (the script
copies both). Steam lobby advertisement (`NETDIAG host advertised`
in `Nightmare\Saved\Logs\Nightmare.log`, Development config only)
can only be verified on a machine with Steam logged in.

## 8. What "done" looks like

- `git lfs pull` clean; project opens with no missing-asset warnings
  for `L_Dev`.
- Build succeeds; Automation tests pass except the known Music
  volume item; acceptance harness passes its non-flake checks.
- PIE: western town buildings/props visible (not greybox), basic
  enemy = hunchback tentacle, special infected = slender leaper,
  observer hand HUD renders, Chinese UI text renders.
- Package: per-category counts non-zero, fonts present under
  `Nightmare\ThirdParty\Fonts`, `steam_appid.txt` in both places.
