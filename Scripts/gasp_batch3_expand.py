"""Batch 3 expand v2: the 12 newly file-copied GASP 8-way loop clips
reference the UEFN skeleton at its original package path, so they
cannot be renamed individually while that path is empty (load fails:
Invalid USkeleton). Route: skeleton/mesh/IK files are also copied
back to the original path (bounded exact files), the whole
/Game/Characters/UEFN_Mannequin tree is rename_directory'd to
SourceUEFN2 (references fixed together, as in stage B), the 12 clips
move into SourceUEFN, the duplicate skeleton/mesh/IK are
consolidated into the existing SourceUEFN ones, SourceUEFN2 is
deleted, then only the new clips are batch-retargeted with the
existing RTG. Agent clone local only, gitignored."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
ORIG = "/Game/Characters/UEFN_Mannequin"
TMP = PROTO + "/SourceUEFN2"
DST_BASE = PROTO + "/SourceUEFN/Animations"
DIRS = ("FL", "FR", "RR", "BL", "BR", "B")

if unreal.EditorAssetLibrary.does_directory_exist(ORIG):
    ok = unreal.EditorAssetLibrary.rename_directory(ORIG, TMP)
    print("EXPAND_RENAME_DIR", ok)
else:
    print("EXPAND_NO_ORIG_DIR (already renamed?)")

new_packages = []
for gait in ("Walk", "Run"):
    for d in DIRS:
        name = "M_Neutral_%s_Loop_%s" % (gait, d)
        src = "%s/Animations/%s/%s" % (TMP, gait, name)
        dst = "%s/%s/%s" % (DST_BASE, gait, name)
        if unreal.EditorAssetLibrary.does_asset_exist(dst):
            print("EXPAND_SKIP_EXISTS", dst)
            new_packages.append(dst)
            continue
        try:
            ok = unreal.EditorAssetLibrary.rename_asset(src, dst)
        except Exception as e:
            ok = "ERR " + str(e)
        print("EXPAND_RENAME", name, ok)
        if ok is True:
            new_packages.append(dst)
print("EXPAND_NEW_COUNT", len(new_packages))

# Consolidate duplicate skeleton/mesh/IK into the existing ones so
# the moved clips reference SourceUEFN assets, then drop the tmp tree.
for rel in ("Meshes/SK_UEFN_Mannequin", "Meshes/SKM_UEFN_Mannequin",
            "Rigs/IK_UEFN_Mannequin"):
    keep = unreal.load_asset(PROTO + "/SourceUEFN/" + rel)
    dup_path = TMP + "/" + rel
    dup = unreal.load_asset(dup_path)
    print("EXPAND_CONSOLIDATE", rel, bool(keep), bool(dup))
    if keep and dup:
        try:
            print("EXPAND_CONSOLIDATE_OK", rel,
                  unreal.EditorAssetLibrary.consolidate_assets(keep, [dup]))
        except Exception as e:
            print("EXPAND_CONSOLIDATE_ERR", rel, e)
try:
    print("EXPAND_SAVE", unreal.EditorAssetLibrary.save_directory(
        PROTO, only_if_is_dirty=False, recursive=True))
except Exception as e:
    print("EXPAND_SAVE_ERR", e)
if unreal.EditorAssetLibrary.does_directory_exist(TMP):
    print("EXPAND_DELETE_TMP",
          unreal.EditorAssetLibrary.delete_directory(TMP))

# Retarget only clips whose SV_ output does not exist yet.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
by_package = {}
for a in registry.get_assets_by_path(DST_BASE, recursive=True):
    if str(a.asset_class_path.asset_name) == "AnimSequence":
        by_package[str(a.package_name)] = a
todo = []
for pkg in new_packages:
    out_name = "SV_" + pkg.rsplit("/", 1)[-1]
    if unreal.EditorAssetLibrary.does_asset_exist(
            PROTO + "/RetargetedSurvivor/" + out_name):
        print("EXPAND_SKIP_RETARGETED", out_name)
    elif pkg in by_package:
        todo.append(by_package[pkg])
    else:
        print("EXPAND_NOT_IN_REGISTRY", pkg)
print("EXPAND_RETARGET_TODO", len(todo))

if todo:
    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.set_editor_property("assets_to_retarget", todo)
    inputs.set_editor_property(
        "source_mesh",
        unreal.load_asset(PROTO + "/SourceUEFN/Meshes/SKM_UEFN_Mannequin"))
    inputs.set_editor_property(
        "target_mesh",
        unreal.load_asset("/Game/Art/Characters/survivor_suited/"
                          "survivor_suited/SkeletalMeshes/Human"))
    inputs.set_editor_property(
        "ik_retarget_asset",
        unreal.load_asset(PROTO + "/Rigs/RTG_UEFN_to_Survivor"))
    inputs.set_editor_property("target_path", PROTO + "/RetargetedSurvivor")
    inputs.set_editor_property("use_source_path", False)
    inputs.set_editor_property("prefix", "SV_")
    inputs.set_editor_property("overwrite_existing_files", False)
    inputs.set_editor_property("include_referenced_assets", False)
    results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    print("EXPAND_RETARGET_RESULT", len(results),
          [str(r.package_name) for r in results])
    unreal.EditorAssetLibrary.save_directory(
        PROTO, only_if_is_dirty=False, recursive=True)

out = [a for a in registry.get_assets_by_path(
    PROTO + "/RetargetedSurvivor", recursive=True)
    if str(a.asset_class_path.asset_name) == "AnimSequence"]
print("EXPAND_TOTAL_RETARGETED", len(out),
      sorted(str(a.asset_name) for a in out))
left = registry.get_assets_by_path("/Game/Characters", recursive=True)
print("EXPAND_LEFTOVER_CHARACTERS", len(left),
      [str(a.package_name) for a in left])
print("EXPAND_DONE")
