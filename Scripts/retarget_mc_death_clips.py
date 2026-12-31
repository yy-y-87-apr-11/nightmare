"""Retarget MC Sample fall-to-floor candidates onto the survivor.

MC Sample ships no IK rig, so build an auto-template IK rig for the
MCUE5v2 skeleton (same route as GASP stage C+D), an RTG to the
existing survivor IK rig, and batch-retarget the candidates.
Outputs under /Game/Art/Characters/MCDeathRetargeted (agent clone
local only, gitignored Fab-derived assets; never commit them).
Gameplay uses SVM_am_InjuredBelly_DropToFloor; the others are
retargeted for comparison captures. Root motion is disabled on the
outputs (in-place: CMC owns the capsule, the clip owns the body).
"""
import unreal

OUT = "/Game/Art/Characters/MCDeathRetargeted"
SRC_MESH = "/Game/MC_Sample/Demo/Characters/MCUE5v2/Meshes/SKM_MCUE5v2"
TGT_IK = "/Game/Art/Characters/GASPPrototype/Rigs/IK_Survivor_MakeHuman"
TGT_MESH = ("/Game/Art/Characters/survivor_suited/survivor_suited"
            "/SkeletalMeshes/Human")
CANDIDATES = [
    "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor",
    "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor_Loop",
    "/Game/MC_Sample/Animations/Fight/af_Ready_Fight_01_Knockdown_B",
    "/Game/MC_Sample/Animations/Fight/af_Ready_Fight_02_Kickdown_B",
    "/Game/MC_Sample/Animations/ProneCrawl/am_Stand_Trans_ProneCrawl",
]

tools = unreal.AssetToolsHelpers.get_asset_tools()
src_mesh = unreal.load_asset(SRC_MESH)
tgt_ik = unreal.load_asset(TGT_IK)
tgt_mesh = unreal.load_asset(TGT_MESH)
print("MCDEATH_LOAD", bool(src_mesh), bool(tgt_ik), bool(tgt_mesh))
if not (src_mesh and tgt_ik and tgt_mesh):
    raise SystemExit("MCDEATH_ABORT load failure")

# --- Source IK rig (auto template, MCUE5v2 is UE5-mannequin family) ---
src_ik = unreal.load_asset(OUT + "/IK_MCUE5v2")
if not src_ik:
    src_ik = tools.create_asset("IK_MCUE5v2", OUT, unreal.IKRigDefinition,
                                unreal.IKRigDefinitionFactory())
    ctrl = unreal.IKRigController.get_controller(src_ik)
    print("MCDEATH_SRC_IK_SET_MESH", ctrl.set_skeletal_mesh(src_mesh))
    auto = ctrl.apply_auto_generated_retarget_definition()
    print("MCDEATH_SRC_IK_AUTO_TEMPLATE", auto)
    if not auto:
        raise SystemExit("MCDEATH_ABORT no auto template for MC skeleton")
    print("MCDEATH_SRC_IK_ROOT", ctrl.get_retarget_root())
    for chain in ctrl.get_retarget_chains():
        name = str(chain.get_editor_property("chain_name"))
        print("MCDEATH_SRC_CHAIN", name,
              ctrl.get_retarget_chain_start_bone(name), "->",
              ctrl.get_retarget_chain_end_bone(name))
    print("MCDEATH_SRC_IK_SAVE", unreal.EditorAssetLibrary.save_asset(
        OUT + "/IK_MCUE5v2", only_if_is_dirty=False))

# --- Retargeter ---
rtg = unreal.load_asset(OUT + "/RTG_MCUE5v2_to_Survivor")
if not rtg:
    rtg = tools.create_asset("RTG_MCUE5v2_to_Survivor", OUT,
                             unreal.IKRetargeter, unreal.IKRetargetFactory())
    rctrl = unreal.IKRetargeterController.get_controller(rtg)
    SRC = unreal.RetargetSourceOrTarget.SOURCE
    TGT = unreal.RetargetSourceOrTarget.TARGET
    rctrl.set_ik_rig(SRC, src_ik)
    rctrl.set_ik_rig(TGT, tgt_ik)
    rctrl.set_preview_mesh(SRC, src_mesh)
    rctrl.set_preview_mesh(TGT, tgt_mesh)
    rctrl.add_default_ops()
    rctrl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    rctrl.auto_align_all_bones(TGT)
    tgt_ctrl = unreal.IKRigController.get_controller(tgt_ik)
    for chain in tgt_ctrl.get_retarget_chains():
        name = str(chain.get_editor_property("chain_name"))
        try:
            print("MCDEATH_MAP", name, "<-", rctrl.get_source_chain(name))
        except Exception as e:
            print("MCDEATH_MAP_ERR", name, e)
    print("MCDEATH_RTG_SAVE", unreal.EditorAssetLibrary.save_asset(
        OUT + "/RTG_MCUE5v2_to_Survivor", only_if_is_dirty=False))

# --- Batch retarget candidates ---
registry = unreal.AssetRegistryHelpers.get_asset_registry()
# Gitignored MC_Sample may be absent from the cached asset
# registry in a headless commandlet (TODO=0, 2026-12-31);
# force a scan first (same fix as Megascans UI materials).
registry.scan_paths_synchronous(["/Game/MC_Sample/Animations"], True)
assets = []
for path in CANDIDATES:
    name = path.rsplit("/", 1)[-1]
    if unreal.EditorAssetLibrary.does_asset_exist(OUT + "/SVM_" + name):
        print("MCDEATH_SKIP_EXISTS", name)
        continue
    found = [a for a in registry.get_assets_by_path(
        path.rsplit("/", 1)[0], recursive=True)
        if str(a.asset_name) == name]
    print("MCDEATH_ASSETDATA", name, len(found))
    assets += found
print("MCDEATH_TODO", len(assets), [str(a.asset_name) for a in assets])
if assets:
    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.set_editor_property("assets_to_retarget", assets)
    inputs.set_editor_property("source_mesh", src_mesh)
    inputs.set_editor_property("target_mesh", tgt_mesh)
    inputs.set_editor_property("ik_retarget_asset", rtg)
    inputs.set_editor_property("target_path", OUT)
    inputs.set_editor_property("use_source_path", False)
    inputs.set_editor_property("prefix", "SVM_")
    inputs.set_editor_property("overwrite_existing_files", False)
    inputs.set_editor_property("include_referenced_assets", False)
    result = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    print("MCDEATH_RESULT", len(result),
          [str(r.package_name) for r in result])

# --- In-place + verify pelvis trajectory on outputs ---
for path in CANDIDATES:
    name = "SVM_" + path.rsplit("/", 1)[-1]
    clip = unreal.load_asset(OUT + "/" + name)
    if not clip:
        print("MCDEATH_OUT_MISSING", name)
        continue
    clip.set_editor_property("enable_root_motion", False)
    length = clip.get_play_length()
    samples = []
    for frac in (0.0, 0.5, 1.0):
        t = min(frac * length, max(length - 0.001, 0.0))
        pose = clip.get_anim_pose_at_time(t, unreal.AnimPoseEvaluationOptions())
        pelvis = pose.get_bone_pose("pelvis", unreal.AnimPoseSpaces.WORLD).translation
        head = pose.get_bone_pose("head", unreal.AnimPoseSpaces.WORLD).translation
        samples.append("t=%.2f pelvisZ=%.0f headZ=%.0f" % (t, pelvis.z, head.z))
    skel = clip.get_editor_property("skeleton")
    print("MCDEATH_OUT", name, "len=%.3f" % length,
          "rootmotion=%s" % clip.get_editor_property("enable_root_motion"),
          "skel=%s" % (skel.get_path_name() if skel else None),
          " | ".join(samples))
print("MCDEATH_SAVE", unreal.EditorAssetLibrary.save_directory(
    OUT, only_if_is_dirty=False, recursive=True))
print("MCDEATH_DONE")
