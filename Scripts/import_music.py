import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
# Stable Audio three-segment tracks; original full track untouched.
TRACKS = {"music_menu": True, "music_gameplay": True, "music_ending": False}
for name, looping in TRACKS.items():
    src = os.path.join(PROJECT_DIR, "ThirdParty", "StableAudio", name + ".wav")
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
            asset.set_editor_property("looping", looping)
            unreal.EditorAssetLibrary.save_loaded_asset(asset)
            print("MUSIC_LOOP", name, "looping=%s duration=%s" % (looping, asset.get_editor_property("duration")))
print("MUSIC_IMPORT_DONE")
