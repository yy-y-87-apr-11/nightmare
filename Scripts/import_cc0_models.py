"""Import CC0 glTF prop models (Poly Haven) into /Game/Art/Props."""
import glob
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
MODELS_DIR = os.path.join(PROJECT_DIR, "ThirdParty", "CC0", "models")
DEST = "/Game/Art/Props"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

for folder in sorted(glob.glob(os.path.join(MODELS_DIR, "*"))):
    if not os.path.isdir(folder):
        continue
    gltfs = glob.glob(os.path.join(folder, "*.gltf"))
    if not gltfs:
        continue
    name = os.path.basename(folder)
    task = unreal.AssetImportTask()
    task.filename = gltfs[0]
    task.destination_path = DEST + "/" + name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    unreal.log("CC0 MODEL DONE " + name)
unreal.log("CC0 MODELS ALL DONE")
