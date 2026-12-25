"""Stage C+D: survivor IK Rig + UEFN->Survivor RTG + batch retarget
the 8 GASP prototype clips onto the MakeHuman survivor skeleton.
All outputs under /Game/Art/Characters/GASPPrototype (agent clone
local only, gitignored). No gameplay integration."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
SRC_IK_PATH = PROTO + "/SourceUEFN/Rigs/IK_UEFN_Mannequin"
SRC_MESH_PATH = PROTO + "/SourceUEFN/Meshes/SKM_UEFN_Mannequin"
SURV_MESH_PATH = ("/Game/Art/Characters/survivor_suited/survivor_suited"
                  "/SkeletalMeshes/Human")
IK_PATH = PROTO + "/Rigs"
IK_NAME = "IK_Survivor_MakeHuman"
RTG_NAME = "RTG_UEFN_to_Survivor"
OUT_DIR = PROTO + "/RetargetedSurvivor"

tools = unreal.AssetToolsHelpers.get_asset_tools()
for p in (IK_PATH + "/" + IK_NAME, IK_PATH + "/" + RTG_NAME, OUT_DIR):
    if unreal.EditorAssetLibrary.does_asset_exist(p) or \
            unreal.EditorAssetLibrary.does_directory_exist(p):
        raise SystemExit("STAGECD_ABORT exists: " + p)

src_ik = unreal.load_asset(SRC_IK_PATH)
src_mesh = unreal.load_asset(SRC_MESH_PATH)
surv_mesh = unreal.load_asset(SURV_MESH_PATH)
print("STAGECD_LOADED", bool(src_ik), bool(src_mesh), bool(surv_mesh))
if not (src_ik and src_mesh and surv_mesh):
    raise SystemExit("STAGECD_ABORT load failure")

# --- Survivor IK Rig ---
ik = tools.create_asset(IK_NAME, IK_PATH, unreal.IKRigDefinition,
                        unreal.IKRigDefinitionFactory())
print("STAGECD_IK_CREATED", ik)
ctrl = unreal.IKRigController.get_controller(ik)
print("STAGECD_SET_MESH", ctrl.set_skeletal_mesh(surv_mesh))
auto = ctrl.apply_auto_generated_retarget_definition()
print("STAGECD_AUTO_TEMPLATE", auto)
if not auto:
    print("STAGECD_MANUAL_CHAINS")
    ctrl.set_retarget_root("pelvis")
    try:
        ctrl.set_root_motion_bone("Root")
    except Exception as e:
        print("STAGECD_ROOT_MOTION_BONE_ERR", e)
    for goal, bone in (("LeftHandIK", "hand_l"), ("RightHandIK", "hand_r"),
                       ("LeftFootIK", "foot_l"), ("RightFootIK", "foot_r")):
        print("STAGECD_GOAL", goal, ctrl.add_new_goal(goal, bone))
    chains = [
        ("Root", "pelvis", "pelvis", "None"),
        ("Spine", "spine_01", "spine_03", "None"),
        ("Neck", "neck_01", "neck_01", "None"),
        ("Head", "head", "head", "None"),
    ]
    for side, s in (("Left", "l"), ("Right", "r")):
        chains += [
            (side + "Clavicle", "clavicle_" + s, "clavicle_" + s, "None"),
            (side + "Arm", "upperarm_" + s, "hand_" + s, side + "HandIK"),
            (side + "Thumb", "thumb_01_" + s, "thumb_03_" + s, "None"),
            (side + "Index", "index_01_" + s, "index_03_" + s, "None"),
            (side + "Middle", "middle_01_" + s, "middle_03_" + s, "None"),
            (side + "Ring", "ring_01_" + s, "ring_03_" + s, "None"),
            (side + "Pinky", "pinky_01_" + s, "pinky_03_" + s, "None"),
            (side + "Leg", "thigh_" + s, "foot_" + s, side + "FootIK"),
            (side + "Toe", "ball_" + s, "ball_" + s, "None"),
        ]
    for name, start, end, goal in chains:
        print("STAGECD_CHAIN_ADD", name,
              ctrl.add_retarget_chain(name, start, end, goal))
print("STAGECD_IK_ROOT", ctrl.get_retarget_root())
for chain in ctrl.get_retarget_chains():
    name = str(chain.get_editor_property("chain_name"))
    try:
        start = ctrl.get_retarget_chain_start_bone(name)
        end = ctrl.get_retarget_chain_end_bone(name)
        goal = ctrl.get_retarget_chain_goal(name)
    except Exception as e:
        start = end = goal = "ERR " + str(e)
    print("STAGECD_CHAIN", name, start, "->", end, "goal=", goal)
print("STAGECD_IK_SAVE",
      unreal.EditorAssetLibrary.save_asset(IK_PATH + "/" + IK_NAME,
                                           only_if_is_dirty=False))

# --- Retargeter ---
rtg = tools.create_asset(RTG_NAME, IK_PATH, unreal.IKRetargeter,
                         unreal.IKRetargetFactory())
print("STAGECD_RTG_CREATED", rtg)
rctrl = unreal.IKRetargeterController.get_controller(rtg)
SRC = unreal.RetargetSourceOrTarget.SOURCE
TGT = unreal.RetargetSourceOrTarget.TARGET
rctrl.set_ik_rig(SRC, src_ik)
rctrl.set_ik_rig(TGT, ik)
rctrl.set_preview_mesh(SRC, src_mesh)
rctrl.set_preview_mesh(TGT, surv_mesh)
rctrl.add_default_ops()
rctrl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
rctrl.auto_align_all_bones(TGT)
for chain in ctrl.get_retarget_chains():
    name = str(chain.get_editor_property("chain_name"))
    try:
        print("STAGECD_MAP", name, "<-", rctrl.get_source_chain(name))
    except Exception as e:
        print("STAGECD_MAP_ERR", name, e)
print("STAGECD_RTG_SAVE",
      unreal.EditorAssetLibrary.save_asset(IK_PATH + "/" + RTG_NAME,
                                           only_if_is_dirty=False))

# --- Batch retarget ---
registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = registry.get_assets_by_path(PROTO + "/SourceUEFN/Animations",
                                     recursive=True)
assets = [a for a in assets
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
print("STAGECD_BATCH_INPUT", len(assets),
      [str(a.package_name) for a in assets])
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.set_editor_property("assets_to_retarget", assets)
inputs.set_editor_property("source_mesh", src_mesh)
inputs.set_editor_property("target_mesh", surv_mesh)
inputs.set_editor_property("ik_retarget_asset", rtg)
inputs.set_editor_property("target_path", OUT_DIR)
inputs.set_editor_property("use_source_path", False)
inputs.set_editor_property("prefix", "SV_")
inputs.set_editor_property("overwrite_existing_files", False)
inputs.set_editor_property("include_referenced_assets", False)
results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
print("STAGECD_BATCH_RESULT", len(results),
      [str(r.package_name) for r in results])
print("STAGECD_SAVE_DIR",
      unreal.EditorAssetLibrary.save_directory(PROTO, only_if_is_dirty=False,
                                              recursive=True))
print("STAGECD_DONE")
