# Game Animation Sample (GASP) inventory — Nightmare batch 0

- Date: 2026-12-24. Source: `D:\DDD\agent\GameAnimationSample` via `nightmare-agent` SSH (`whoami` = `laptop-1kvutb9r\nightmare-agent`). Inventory only; nothing migrated or modified.
- Project: UE 5.8 (`EngineAssociation: 5.8`), Content 3,898 files listed. Main animation set is UEFN Mannequin: 2,363 files under `Characters/UEFN_Mannequin`, of which Animations: Run 457, Walk 452, Crouch 431, MotionMatchingData 199, Interactions 187, Jump 145, Traversal 145, Sprint 65, Idle 48, Ragdoll 47, AimOffset 45, Slide 40.
- Asset paths below are Content-relative; in-editor they are `/Game/<path without .uasset>`.

## Skeletons and retargeting

- Source skeleton: `Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.uasset` (+ `SKM_UEFN_Mannequin`, `Rigs/IK_UEFN_Mannequin`, `Rigs/CR_UEFN_Mannequin_FullBodyIK`, `Rigs/ABP_UEFN_Mannequin_PostProcess`, `Rigs/PA_UEFN_Mannequin`).
- Retarget targets provided: UE5 Manny/Quinn (`Characters/UE5_Mannequins/Meshes/SK_Mannequin`, `Rigs/RTG_UEFN_to_UE5_Mannequin`, `IK_UE5_Mannequin_Retarget`, `CR_Mannequin_Body/Procedural/BasicFootIK`), UE4 Mannequin (`RTG_UEFN_to_UE4_Mannequin`), Echo (`Characters/Echo/Meshes/SK_Echo`, `RTG_UEFN_to_Echo`), Paragon TwinBlast (`SK_TwinBlast`, `RTG_UEFN_to_TwinBlast`), MetaHuman (`MetaHumans/Common/Common/Rigs/RTG_UEFN_to_Metahuman_nrw` and `_ovw`, `IK_Metahuman_Retarget`, `IK_metahuman`, `RTG_metahuman`).
- Runtime-retarget example BPs: `Blueprints/RetargetedCharacters/BP_Manny|BP_Quinn|BP_Echo|BP_Twinblast|BP_UE4_Mannequin` + `ABP_GenericRetarget`.
- MetaHumans folder (365 files): one built character `MetaHumans/Kellan/BP_Kellan` (male medium normal-weight body `MetaHumans/Kellan/Male/Medium/NormalWeight/Body/m_med_nrw_body`, face mesh, hair/eyelash groom bindings) plus Common male/female body parts, face archetype skeleton, clothing (hoodie, casual sneakers), `MetaHuman_ControlRig` (20.5MB), face ControlRigs. Kellan is a reference for MetaHuman locomotion retarget, not a Nightmare survivor candidate as-is (modern clothing/hair).
- Echo (134 files) is a stylized western-ish female character with own skeleton; useful only as retarget proof, style does not meet L4D2 realistic baseline.

## AnimBP / PoseSearch / Chooser / ControlRig

- Sandbox characters: `Blueprints/SandboxCharacter_CMC` + `SandboxCharacter_CMC_ABP` (CharacterMovementComponent route), `SandboxCharacter_Mover` + `SandboxCharacter_Mover_ABP` (Mover route), `SandboxCharacter_Mover_Ragdoll`, interfaces `BPI_SandboxCharacter_ABP/Pawn`, components `AC_TraversalLogic`, `AC_PreCMCTick`, `AC_PostABPTick`.
- PoseSearch: 169 `PSD_*` databases, 34 `PSS_*` schemas. Key: `Characters/UEFN_Mannequin/Animations/MotionMatchingData/CHT_PoseSearchDatabases` (+ Dense/Sparse/ExtremeSparse/Relaxed/Mover variants), Databases split Relaxed 89 / Dense 35 / Sparse 16 / Extreme_Sparse 17; e.g. `PSD_Relaxed_Stand_Walk_F_Loops`, `PSD_Relaxed_Stand_Run_Loops`, `PSD_Relaxed_Crouch_Walk_Loops`, `PSD_Traversal`, `PSD_Ragdoll`.
- Chooser: 17 `CHT_*` tables incl. `CHT_PoseSearchDatabases*`, `Animations/Traversal/CHT_TraversalAnims|CHT_TraversalMontages_CMC|CHT_TraversalMontages_Mover`, `Animations/Interactions/CHT_CharacterInteractionPSDs`, `Animations/Ragdoll/CHT_GetUpMontages`.
- ControlRig: `CR_UEFN_Mannequin_FullBodyIK`, `Blueprints/ControlRigs/CR_Biped_FootPlacement`, UE5 `CR_Mannequin_Body/Procedural/BasicFootIK`, Echo/TwinBlast post-process ABPs, MetaHuman ControlRigs.
- Anim modifiers/notifies in `Blueprints/AnimModifiers` (footstep phase, IK foot root copy, warping alphas) and `Blueprints/AnimNotifies` (foley, motion warping, capsule override) — dependencies if PSD clips are migrated with curves/notifies intact.

## Exact clips for Nightmare needs (UEFN Mannequin, `Characters/UEFN_Mannequin/Animations/`)

- Idle: `Idle/M_Neutral_Stand_Idle_Loop`, `Idle/M_Relaxed_Stand_Idle_Loop`, breaks `M_Neutral_Stand_Idle_Break_v01..v06`, `M_Relaxed_Stand_Idle_Break_v01..v12`, additive `Idle/M_Additive_Stand_Breath`, turns `Idle/M_Neutral_Stand_Turn_045/090/135/180_L|R` (also Relaxed set).
- Walk 8-way loops: `Walk/M_Neutral_Walk_Loop_F|FL|FR|LL|LR|RL|RR|BL|BR|B` (+ `F_L_20/F_R_20`, `LR_offset/RR_offset`); same set under `M_Relaxed_Walk_Loop_*`. This directly solves the missing strafe clip.
- Run 8-way loops: `Run/M_Neutral_Run_Loop_F|FL|FR|LL|LR|RL|RR|BL|BR|B`, `Run/M_Neutral_Run_Loop_Strafe_FL|Strafe_BR`; Relaxed equivalents. Sprint: `Sprint/M_Neutral_Sprint_Loop_F|FL|FR` only (forward-biased).
- Starts/stops/pivots: Walk and Run each have ~175 pivot/start/stop clips, e.g. `Walk/M_Neutral_Walk_Pivot_F_B_Lfoot|Rfoot`, `Walk/M_Neutral_Walk_Pivot_BL_FR_*`, `Crouch/M_Neutral_Crouch_Start_F_Lfoot`, `Crouch/M_Neutral_Crouch_Stop_F_Lfoot`, transitions `Walk/M_Neutral_Transition_Run_to_Walk_Lfoot|Rfoot`. Full set is Motion Matching data; for a state-machine AnimBP only a curated subset is needed.
- Jump/fall/land (145): `Jump/M_Neutral_Jump_F_Start_Across_Lfoot|Rfoot`, `Jump/M_Neutral_Jump_F_Off_Walk_Lfoot|Rfoot`, `Jump/M_Neutral_Jump_F_Off_Run_*`, `Jump/M_Neutral_Jump_Loop_Fall`, `Jump/M_Relaxed_Jump_Loop_Fall`, landings `Jump/M_Neutral_Jump_F_Land_Stand_Light_Lfoot|Rfoot`, `..._Land_Run_Heavy_*`, `..._Land_Stumble_*`, backward variants `M_Neutral_Jump_B_Land_*`, `M_Neutral_Jump_B_Off_Run_*`.
- Roll: no standalone dodge-roll. Only `Jump/M_Neutral_Jump_F_Land_Roll_Lfoot|Rfoot` (landing roll) and ragdoll getup rolls `Ragdoll/M_ragdoll_getup_roll_L|R` (+ montages `AM_M_ragdoll_getup_roll_L|R`). Nightmare's existing RollTuck remains necessary or must be re-authored/retargeted from MC Sample.
- Crouch (431): `Crouch/M_Neutral_Crouch_Loop_F|FL|FR|LL|LR|RL|RR|BL|BR|B`, `Idle/M_Neutral_Crouch_Idle_Loop`, `Crouch/M_Neutral_Crouch_Idle_Turn_045..180_L|R`, starts/stops/refaces per direction.
- Aim: `AimOffset/BS_Neutral_AO_Stand`, `BS_Neutral_AO_Stand_NoSmoothing`, pose grid `AimOffset/M_Neutral_AO_Crouch_X±45/90/135_Y±90/0` etc. (45 files). Aim offset only — no weapon hold/fire/reload clips.
- Traversal (145): Hurdle 40, Catch 43, Mantle 25, Climb 24, Vault 9; e.g. `Traversal/Catch/Hurdle/M_Neutral_Traversal_Catch_Hurdle_med_stand`, montages `AM_M_Neutral_Traversal_Climb_Start_2_5_stand_F_Lfoot`. Needs MotionWarping + traversal logic (`AC_TraversalLogic`) to use properly.
- Slide (40): `Slide/M_Neutral_Slide_FootOut_Into_Lfoot|Loop|Out_Moving_Run`, KneesOut variants.
- Interactions (187): Bench sit 27, Shoves 37, Tackle 57, Takedowns 65 (paired attacker/victim `AM_M_relaxed_takedown_walk_F_A|V` pattern), `CHT_CharacterInteractionPSDs`. No pickup/use/press-button clips.
- Ragdoll/getup (47): `Ragdoll/AM_M_ragdoll_getup_stand_F|B|L|R`, `AM_M_ragdoll_getup_Run_F|B`, blendspaces `BS_Ragdoll_Flail|Reach|Rolling_Poses`.

## Not present in GASP (filename search over all 3,898 files)

- Reload: 0. Pickup/pick_up: 0. Use: 0. Weapon/rifle/pistol/shoot/attack animation clips: 0 (only foley punch audio and TwinBlast pistol materials). Hit/hurt reaction clips: 0. Death/die clips: 0 (only Paragon `MF_DeathFade` material). Combat, reload, pickup/use, hit, death must come from MC Sample Animation Pack, existing Nightmare clips, or new authoring.

## Plugins required (from GameAnimationSample.uproject)

PoseSearch, Chooser, AnimationWarping, MotionWarping, AnimationLocomotionLibrary, AnimationLayering, Mover, ChaosMover, NetworkPrediction, MoverExamples, Locomotor, SmartObjects, GameplayInteractions, HairStrands, RigLogic, LiveLink, LiveLinkControlRig, CurveExpression, DrawDebugLibrary, MovieSceneAnimMixer, ModelingToolsEditorMode (editor only).

Gating factors for Nightmare:
- Nightmare currently enables none of PoseSearch/Chooser/MotionWarping/Mover. Adopting full Motion Matching = enable PoseSearch+Chooser (+AnimationWarping/MotionWarping for traversal), migrate PSDs with their clip sets and curves, and rebuild AnimBP around `SandboxCharacter_CMC_ABP` logic. Adopting only curated clips (8-way loops, idle, jump, crouch, aim offset) needs no new plugin but requires retarget UEFN→target skeleton (MetaHuman RTG provided) and root-motion/in-place checks per clip.
- Mover/ChaosMover/NetworkPrediction route conflicts with Nightmare's existing CMC + Steam multiplayer; CMC sandbox variant is the compatible reference. Do not migrate Mover character.
- Fab/Epic sample content: keep originals out of the public repo; migrate selected assets into agent clone only, record in ART_PREPRODUCTION_TRACKING.txt.
- MetaHuman retarget path exists (`RTG_UEFN_to_Metahuman_nrw/ovw`) but SurvivorPrototype auto-rig/texture is still blocked on Epic account authorization; verify retarget quality only after that clears.

## Prototype result (2026-12-24, batch 0/3, agent clone local only)

Goal was to assess UEFN -> current survivor retarget without gameplay
integration, commit, or push. Result: feasible, prototyped end to end.
All outputs live only in the agent clone under
`Content/Art/Characters/GASPPrototype/` (gitignored in both the agent
clone and the local repo `.gitignore`; verified with
`git check-ignore`). Nothing was integrated into gameplay, no existing
Nightmare asset was overwritten, and `GameAnimationSample` was not
modified (read-only copy source). SSH `whoami` was
`laptop-1kvutb9r\nightmare-agent` before every remote step; Editor was
not running; agent clone branch `fix/pie-contract-alignment` with
pre-existing local changes left untouched.

### Current survivor skeleton / IK rig assessment

- Survivor: MakeHuman `Human_Skeleton`
  (`/Game/Art/Characters/survivor_suited/survivor_suited/SkeletalMeshes/`),
  53 bones, UE5-style names (`pelvis`, `spine_01..03`, `neck_01`,
  `head`, `clavicle_l/r`, `upperarm/lowerarm/hand_l/r`, fingers
  `thumb_01_l` etc., `thigh/calf/foot/ball_l/r`, root `Root`), no IK
  or twist bones.
- Nightmare had zero `IKRigDefinition` / `IKRetargeter` assets
  (AssetRegistry probe), so no existing RTG targets the survivor;
  GASP's provided RTGs target UE5/UE4/Echo/TwinBlast/MetaHuman only.
  A new survivor IK Rig was required -- and
  `IKRigController.apply_auto_generated_retarget_definition()`
  matched the skeleton to a known template automatically
  (retarget root `pelvis`; chains Spine/Neck/Head, Left/Right
  Leg+Foot(ball), Clavicle, Arm with HandIK/FootIK goals, five
  finger chains per hand).

### Migration route warning (evidence)

- `AssetTools.migrate_packages` from the GASP project is NOT bounded:
  migrating 9 packages (8 clips + `IK_UEFN_Mannequin`) transitively
  pulled foley notify BPs, audio banks, post-process ABP, aim-offset
  blendspaces and hundreds of clips -- 656 files / 823,533,472 bytes
  under `Content/Characters` plus 318 spill files / ~17.5MB under
  `Content/Audio|Blueprints|Misc` before the process was killed.
  All 974 spill files were deleted and pre-existing files verified
  intact (Audio back to 14, Blueprints back to 6, Misc/Characters
  absent). Do not use migrate_packages for GASP clips.
- Bounded route used instead: file-copy exactly 11 `.uasset`
  (8 clips + `SK_UEFN_Mannequin` + `SKM_UEFN_Mannequin` +
  `IK_UEFN_Mannequin`, 14,898,755 bytes) preserving package paths,
  then editor `rename_directory`
  `/Game/Characters/UEFN_Mannequin` ->
  `/Game/Art/Characters/GASPPrototype/SourceUEFN`, which fixed
  internal references and left no redirectors.

### Assets created (21 files, 22,307,569 bytes total)

- `SourceUEFN/` -- 11 files, 14,823,262 bytes: the 8 test clips
  (stand idle 10.0s, walk F 4.0s, walk LL strafe 3.7s, run F 2.5s,
  run LL strafe 2.37s, jump fall loop 3.33s, jump land light Lfoot
  2.77s, crouch idle 10.0s; all `enable_root_motion=True`), UEFN
  skeleton, preview mesh, source IK rig. Note: source mesh material/
  post-process ABP and foley notify BPs were deliberately not copied;
  clips load with invalid-GameplayTag foley warnings only in the
  pre-rename log, 0 warnings in the final fresh verify.
- `Rigs/IK_Survivor_MakeHuman` (47,418 bytes) -- auto-template IK rig
  for the survivor, goals Left/Right HandIK + FootIK.
- `Rigs/RTG_UEFN_to_Survivor` (20,273 bytes) -- default ops
  (pelvis/FK/IK/root-motion), EXACT chain auto-map, target
  auto-align; manual fix: source `LeftToe/RightToe` -> target
  `LeftFoot/RightFoot` (ball bones), the only unmapped chains.
- `RetargetedSurvivor/SV_*` -- 8 clips, 7,416,583 bytes, batch
  retargeted onto `Human_Skeleton`; lengths identical to source,
  root motion preserved.

### Verification evidence

- Commandlet logs on agent clone `Saved/LoopEngineering/`:
  `probe_retarget_api.log`, `probe_retarget_sig.log`,
  `migrate_gasp_prototype.log` (the killed unbounded migrate),
  `gasp_stage_b.log` (Success, rename True, 11 assets),
  `gasp_stage_cd.log` (Success, auto-template True, batch 8/8),
  `gasp_stage_e.log` (Success, toe fix, verify 8/8 skeleton/length/
  root-motion), `gasp_verify.log` (fresh commandlet: 21/21 assets
  load, 0 errors, 0 warnings).
- Repro scripts backed up in local repo `Scripts/`:
  `gasp_prototype_stage_b.py`, `gasp_prototype_stage_cd.py`,
  `gasp_prototype_stage_e.py`, `gasp_prototype_verify.py`
  (agent copies under `Saved/LoopEngineering/`). The unbounded
  migrate script was intentionally not kept as a reusable tool.

### Still unverified / next steps

- Visual quality: no capture or PIE yet. Retarget pose alignment is
  automatic only; check foot sliding, pelvis height, arm hang,
  finger curl, and strafe direction semantics (LL = left-lead
  variant) in Editor/PIE before any AnimBP work.
- Root motion: clips are root-motion; Nightmare locomotion is
  CMC-driven, so decide in-place conversion vs root-motion extraction
  per clip, and measure walk/run speeds for blendspace/state speeds.
- Not done: AnimBP/state machine, aim offset, starts/stops/pivots,
  crouch locomotion, MetaHuman target (still blocked on Epic auth;
  GASP's `RTG_UEFN_to_Metahuman_*` remains the path there), MC Sample
  combat/reload/pickup clips, cooked size, multiplayer replication
  of any new AnimBP.
- If the survivor is replaced by MetaHuman later, this prototype's
  IK rig/RTG are throwaway; the bounded copy+rename route and the
  migrate_packages warning carry over.

## Integration result (2026-12-24, batch 3, agent clone local only)

- Expanded from 8 to 20 retargeted clips: copied the 12 missing
  Walk/Run loop directions (FL/FR/RR/BL/BR/B) as exact .uasset
  files preserving package paths, plus skeleton/mesh/IK back to the
  original path, `rename_directory` to `SourceUEFN2`, moved clips
  into `SourceUEFN`, consolidated the duplicate skeleton/mesh/IK
  into the existing ones, deleted the tmp tree, batch-retargeted
  only the new clips with the existing RTG. One failure mode found:
  renaming a clip whose skeleton path is empty leaves a broken
  reference (Walk FL first attempt); deleted and redone via the
  directory route. `Scripts/gasp_batch3_expand.py`.
- Measured root-travel speeds by pose sampling
  (`Scripts/gasp_batch3_probe5.py`, `get_anim_pose_at_time`):
  walk F/FL/FR 226.5, LL/RR 203.9, B/BL/BR 169.9 cm/s;
  run 566.3 / 396.4 / 339.7 cm/s. Direction semantics verified:
  clip-local forward +Y, LL travel +X maps to actor left under the
  mesh -90 yaw. Land clip touchdown ~0.5s, absorption pelvis
  75cm at 0.59-0.69s, recovered ~1.25s; fall clip root drops
  linearly (root motion), pose held when root is baked constant.
- Aim upper-body bake (`Scripts/gasp_batch3_bake_all.py`): GASP
  neutral clips have arms down, which would drop the rifle to a
  swinging hip hand and break the aim contract. Duplicated all 20
  clips to `RetargetedSurvivorAim/SVA_*` and overwrote spine_02-up
  tracks (arms, fingers, neck, head) with constant keys sampled
  from the existing CC0 `survivor_suitedAim` pose via
  `AnimDataController.set_bone_track_keys` (Python
  `anim.controller`; data model via `anim.data_model_interface`,
  `anim.data_model` is None in commandlet). Pelvis/legs/spine_01
  remain GASP mocap. Raw `SV_*` clips untouched.
- Root motion: disabled on SVA clips; root track baked constant at
  the reference-frame transform (land: touchdown frame t=0.59,
  first frame root is 618cm up) and `force_root_lock=False`.
  First attempt kept force-root-lock to ref pose and sank the body
  ~90cm (pelvis height lives in the root bone); caught in capture
  round 1 and fixed. CMC owns displacement; play rate =
  ground speed / measured clip speed, clamped 0.55-1.8.
- Gameplay integration in `NightmareDevCharacter` behind the
  existing `SelectLocomotionAnim` priority (Roll > Jump/land >
  Walk/Run/Idle): 8-way sector from actor-space velocity with
  30-degree hysteresis, GASP idle, fall loop below Vz -350
  (rising/apex keep the procedural jump scrub), landing scrub of
  the land clip 0.45-1.25s window, crouch idle loaded but
  preview-only (no crouch input exists). Roll stays RollTuck
  (GASP has no dodge roll); reload has no clip in either set and
  keeps aim pose + timer. Every SVA pointer is nullable with
  per-branch fallback to legacy clips, so a fresh clone without
  the gitignored assets behaves as before. No new replicated
  state; selection derives from replicated velocity/rotation.
- Verification: build succeeded, Automation Tests 203 found /
  LOGIC GATE SUCCEEDED / fail 0 (3 new GASP specs), Acceptance
  38/38. Captures `captures/batch3/batch3_gasp_run8_r1|r2.png`
  and `batch3_gasp_states_r1|r2.png`, inspected two rounds
  (round 1 fixes: camera occluded by fence, root-lock sinking).
  ANIMCAP logs confirm per-pawn clip names match directions.
- Still unverified: PIE feel, foot sliding at backpedal/strafe
  run play rates 1.51-1.77, sector-switch popping, upper-body
  stiffness, simulated-proxy animation in real multiplayer,
  cooked size. Not committed/pushed. If MetaHuman replaces the
  survivor later, SVA assets are throwaway; sector/play-rate/
  fallback code structure carries over.
