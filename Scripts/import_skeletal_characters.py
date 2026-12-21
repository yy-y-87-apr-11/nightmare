"""Import rigged/animated CC0 characters (MakeHuman survivor + Polyy zombies).

Also probes asset classes.

Run headless as nightmare-agent:
  UnrealEditor-Cmd.exe Nightmare.uproject -run=pythonscript -script="Scripts/import_skeletal_characters.py"

GLBs are read from ThirdParty/CC0/characters/ next to the project.
Assets land in /Game/Art/Characters/<name>. Also prints ANIMPROBE lines
listing asset classes under the survivor and Polyy folders so C++ paths can
be verified against what the glTF importer actually produced.
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
CHAR_DIR = os.path.join(PROJECT_DIR, "ThirdParty", "CC0", "characters")
NAMES = ["survivor_suited", "zombie_ragged", "zombie_runner"]

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
for name in NAMES:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(CHAR_DIR, name + ".glb")
    task.destination_path = "/Game/Art/Characters/" + name
    task.automated = True
    task.replace_existing = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    print("IMPORTED", name, task.imported_object_paths)

registry = unreal.AssetRegistryHelpers.get_asset_registry()
for folder in ["/Game/Art/Characters/survivor_suited",
               "/Game/Art/Characters/zombie_ragged",
               "/Game/Art/Characters/zombie_runner"]:
    for data in registry.get_assets_by_path(folder, recursive=True):
        print("ANIMPROBE", folder, data.asset_name, data.asset_class_path.asset_name,
              data.package_name)
print("SKELETAL_IMPORT_DONE")
