"""Stage E: fix toe chain mapping (source LeftToe -> target LeftFoot),
re-run batch retarget with overwrite, then verify all prototype
assets load fresh with expected skeletons/lengths/root motion."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
RTG_PATH = PROTO + "/Rigs/RTG_UEFN_to_Survivor"
SRC_MESH_PATH = PROTO + "/SourceUEFN/Meshes/SKM_UEFN_Mannequin"
SURV_MESH_PATH = ("/Game/Art/Characters/survivor_suited/survivor_suited"
                  "/SkeletalMeshes/Human")
SURV_SKEL = ("/Game/Art/Characters/survivor_suited/survivor_suited"
             "/SkeletalMeshes/Human_Skeleton")

rtg = unreal.load_asset(RTG_PATH)
rctrl = unreal.IKRetargeterController.get_controller(rtg)
print("STAGEE_SET_TOE_L", rctrl.set_source_chain("LeftToe", "LeftFoot"))
print("STAGEE_SET_TOE_R", rctrl.set_source_chain("RightToe", "RightFoot"))
print("STAGEE_MAP_L", rctrl.get_source_chain("LeftFoot"))
print("STAGEE_MAP_R", rctrl.get_source_chain("RightFoot"))
print("STAGEE_RTG_SAVE",
      unreal.EditorAssetLibrary.save_asset(RTG_PATH, only_if_is_dirty=False))

registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(
    PROTO + "/SourceUEFN/Animations", recursive=True)
    if str(a.asset_class_path.asset_name) == "AnimSequence"]
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.set_editor_property("assets_to_retarget", assets)
inputs.set_editor_property("source_mesh", unreal.load_asset(SRC_MESH_PATH))
inputs.set_editor_property("target_mesh", unreal.load_asset(SURV_MESH_PATH))
inputs.set_editor_property("ik_retarget_asset", rtg)
inputs.set_editor_property("target_path", PROTO + "/RetargetedSurvivor")
inputs.set_editor_property("use_source_path", False)
inputs.set_editor_property("prefix", "SV_")
inputs.set_editor_property("overwrite_existing_files", True)
inputs.set_editor_property("include_referenced_assets", False)
results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
print("STAGEE_BATCH_RESULT", len(results))
print("STAGEE_SAVE_DIR",
      unreal.EditorAssetLibrary.save_directory(PROTO, only_if_is_dirty=False,
                                              recursive=True))

# Verify retargeted clips
out = [a for a in registry.get_assets_by_path(
    PROTO + "/RetargetedSurvivor", recursive=True)
    if str(a.asset_class_path.asset_name) == "AnimSequence"]
print("STAGEE_VERIFY_COUNT", len(out))
for a in sorted(out, key=lambda x: str(x.package_name)):
    anim = unreal.load_asset(str(a.package_name))
    if not anim:
        print("STAGEE_VERIFY_FAIL", a.package_name)
        continue
    skel = anim.get_editor_property("skeleton")
    print("STAGEE_VERIFY", str(a.asset_name),
          "len=", anim.get_play_length(),
          "skel_ok=", bool(skel) and skel.get_path_name().startswith(SURV_SKEL),
          "root_motion=", anim.get_editor_property("enable_root_motion"))
print("STAGEE_DONE")
