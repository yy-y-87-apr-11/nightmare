import unreal, os
base = r"D:\DDD\agent\nightmare\ThirdParty\CC0\characters"
for name in ["realistic-zombie-man", "post-apocalyptic-survivor"]:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(base, name + ".glb")
    task.destination_path = "/Game/Art/Characters/" + name.replace("-", "_")
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    print("IMPORTED", name, task.imported_object_paths)
print("REAL_IMPORT_DONE")
