import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
TRACKS = ["music_menu", "music_gameplay", "music_countdown"]
for name in TRACKS:
    src = os.path.join(PROJECT_DIR, "ThirdParty", "CC0", "music", name + ".wav")
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = "/Game/Audio"
    task.replace_existing = True
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    print("MUSIC_IMPORT", name, task.imported_object_paths)
    for path in task.imported_object_paths:
        asset = unreal.EditorAssetLibrary.load_asset(str(path))
        if asset:
            try:
                asset.set_editor_property("looping", True)
                unreal.EditorAssetLibrary.save_loaded_asset(asset)
                print("MUSIC_LOOP", name, "looping=True")
            except Exception as e:
                print("MUSIC_LOOP_FAIL", name, e)
print("MUSIC_IMPORT_DONE")
