import os, unreal
PROJECT_DIR = unreal.Paths.project_dir()
src = os.path.join(PROJECT_DIR, "ThirdParty", "CC0", "models", "bolt_action_rifle_7_62", "bolt_action_rifle_7_62_1k.gltf")
task = unreal.AssetImportTask()
task.filename = src
task.destination_path = "/Game/Art/Weapons/bolt_action_rifle_7_62"
task.replace_existing = True
task.automated = True
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
print("WEAPON_IMPORT", task.imported_object_paths)
registry = unreal.AssetRegistryHelpers.get_asset_registry()
for data in registry.get_assets_by_path("/Game/Art/Weapons/bolt_action_rifle_7_62", recursive=True):
    print("WEAPONPROBE", data.asset_name, data.asset_class_path.asset_name, data.package_name)
print("WEAPON_IMPORT_DONE")
for data in registry.get_assets_by_path("/Game/Art/Weapons/bolt_action_rifle_7_62", recursive=True):
    if data.asset_class_path.asset_name == "StaticMesh":
        mesh = unreal.EditorAssetLibrary.load_asset(str(data.package_name) + "." + str(data.asset_name))
        try:
            box = mesh.get_bounding_box()
            print("WEAPONBOUNDS", data.asset_name, box.min, box.max)
        except Exception as e:
            print("WEAPONBOUNDS_FAIL", data.asset_name, e)
