import unreal, os
base = r"D:\DDD\agent\nightmare\ThirdParty\CC0\characters"
# Characters_Lis (cartoon player) removed 2026-12-20; see SOURCES.md.
for name in ["Zombie_Basic"]:
    src = os.path.join(base, name + ".gltf")
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = "/Game/Art/Characters/" + name
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    print("IMPORTED", name, task.imported_object_paths)
print("CHAR_IMPORT_DONE")
