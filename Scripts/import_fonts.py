import os, unreal
PROJECT_DIR = unreal.Paths.project_dir()
for name in ["PirataOne-Regular.ttf", "Cinzel-Bold.ttf", "Cinzel-Regular.ttf", "NotoSerifTC-Subset.ttf"]:
    src = os.path.join(PROJECT_DIR, "ThirdParty", "Fonts", name)
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = "/Game/Art/Fonts"
    task.replace_existing = True
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    print("FONT_IMPORT", name, task.imported_object_paths)
registry = unreal.AssetRegistryHelpers.get_asset_registry()
for data in registry.get_assets_by_path("/Game/Art/Fonts", recursive=True):
    print("FONTPROBE", data.asset_name, data.asset_class_path.asset_name, data.package_name)
print("FONT_IMPORT_DONE")
