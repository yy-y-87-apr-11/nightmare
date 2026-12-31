"""Import observer hand-bone sprites (CC0 Mint Human Hand Bones,
rendered by Scripts/make_observer_hand_sprites.py) to
/Game/UI/ObserverHands. Run headless as nightmare-agent:
  UnrealEditor-Cmd Nightmare.uproject -run=pythonscript
    -script="Scripts/import_observer_hands.py" -unattended -nop4
"""
import os

import unreal

DEST = "/Game/UI/ObserverHands"
NAMES = ["T_HandOpen_L", "T_HandOpen_R", "T_HandCurl_L",
         "T_HandCurl_R", "T_HandFist_L", "T_HandFist_R"]
project_dir = unreal.Paths.project_dir()
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
for name in NAMES:
    src = os.path.join(project_dir, "Content", "UI", "ObserverHands", name + ".png")
    if not os.path.exists(src):
        unreal.log_error("HANDS source missing " + src)
        raise SystemExit(1)
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    tex = lib.load_asset("%s/%s.%s" % (DEST, name, name))
    if not tex:
        unreal.log_error("HANDS import failed " + name)
        raise SystemExit(1)
    tex.set_editor_property("compression_settings",
                            unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("srgb", True)
    lib.save_asset("%s/%s" % (DEST, name))
    unreal.log("HANDS texture ok " + name)
unreal.log("HANDS ALL DONE")
