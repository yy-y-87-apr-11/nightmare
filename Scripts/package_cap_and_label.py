"""Texture cap + cook label for minimal packaging.

Reads Saved/package_audit.json keep_list:
1. Caps every referenced Texture2D (except /Game/UI) to 1024.
2. Creates/updates /Game/Map/PAL_NightmareCook PrimaryAssetLabel with
   ExplicitAssets = keep closure, CookRule=AlwaysCook, so runtime
   string-loaded assets are cooked without CookAll.
Run headless, Editor closed.
"""
import json
import os

import unreal

PROJECT_DIR = unreal.Paths.project_dir()
AUDIT = os.path.join(PROJECT_DIR, "Saved", "package_audit.json")
with open(AUDIT) as f:
    keep = json.load(f)["keep_list"]

# After plugin changes the asset registry cache is invalidated and the
# async scan may not be done when this commandlet runs; load_asset then
# fails with "could not be found in the Asset Registry" and the label
# would be saved truncated (observed 2026-12-27: explicit 893 -> 46,
# WesterTown/OldWest dropped from the package). Force a synchronous
# scan first, and refuse to save a truncated label below.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(["/Game"], True)

lib = unreal.EditorAssetLibrary
capped = 0
skipped = 0
for pkg in keep:
    if pkg.startswith("/Game/Art/Characters/MetaHuman/"):
        continue  # MetaHuman plugin disabled; prototype excluded from cook
    if pkg.startswith("/Game/UI/"):
        continue
    asset = lib.load_asset(pkg)
    if isinstance(asset, unreal.Texture2D):
        cur = asset.get_editor_property("max_texture_size")
        if cur == 0 or cur > 1024:
            asset.set_editor_property("max_texture_size", 1024)
            lib.save_asset(pkg)
            capped += 1
        else:
            skipped += 1
unreal.log("PKGCAP capped=%d already=%d" % (capped, skipped))

label_path = "/Game/Map/PAL_NightmareCook"
if lib.does_asset_exist(label_path):
    label = lib.load_asset(label_path)
else:
    label = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "PAL_NightmareCook", "/Game/Map", unreal.PrimaryAssetLabel, None)
explicit = []
for pkg in keep:
    if pkg.startswith("/Game/Art/Characters/MetaHuman/"):
        continue  # MetaHuman plugin disabled; prototype excluded from cook
    if pkg.startswith("/Game/SampleAnimationPack"):
        continue  # deleted pack, dangling refs only
    asset = lib.load_asset(pkg)
    if asset:
        explicit.append(asset)
if len(explicit) < 0.9 * len(keep):
    raise RuntimeError(
        "PKGLABEL abort: only %d/%d keep assets loaded; refusing to save "
        "truncated label" % (len(explicit), len(keep)))
label.set_editor_property("explicit_assets", explicit)
rules = label.get_editor_property("rules")
rules.set_editor_property(
    "cook_rule", unreal.PrimaryAssetCookRule.ALWAYS_COOK)
label.set_editor_property("rules", rules)
lib.save_asset(label_path)
unreal.log("PKGLABEL explicit=%d" % len(explicit))
