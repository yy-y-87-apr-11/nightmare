"""Import ZBrush gothic ornament maps into /Game/UI/Gothic.

Source files are produced by Tools/ZBrush/GothicOrnament.txt (button 07)
into ThirdParty/ZBrushGothic/Exports/ next to the project:
    T_Gothic_<Motif>_Normal.png   (tangent space, UE DirectX green)
    T_Gothic_<Motif>_Height.png   (grayscale height from displacement)
    <Motif>_Low.obj / <Motif>_High.obj   (only if IMPORT_MESHES is True)

Run inside the Unreal editor Python, or headless:
    UnrealEditor-Cmd.exe Nightmare.uproject -run=pythonscript ^
        -script="Scripts/import_gothic_ornament.py"

Relief sprites are made by Scripts/make_gothic_relief_sprites.py from
the Height+Normal bakes. Check log lines prefixed GOTHIC_IMPORT.
"""

import os

import unreal

PROJECT_DIR = unreal.Paths.project_dir()
SOURCE_DIR = os.path.join(PROJECT_DIR, "ThirdParty", "ZBrushGothic", "Exports")
DEST = "/Game/UI/Gothic"
MESH_DEST = "/Game/UI/Gothic/Meshes"
IMPORT_MESHES = False

MOTIFS = ["PointedArch", "RoseWindow", "ThornVine", "BloodDrop", "HudCorner"]
MAP_KINDS = ["Normal", "Height", "Relief"]
RELIEF_ONLY = ["HudCornerFrame"]
IMAGE_EXTS = [".png", ".tif", ".tiff", ".tga", ".jpg"]


def find_source(base_name):
    for ext in IMAGE_EXTS:
        path = os.path.join(SOURCE_DIR, base_name + ext)
        if os.path.isfile(path):
            return path
    return None


def import_asset(source_path, dest_path, dest_name):
    task = unreal.AssetImportTask()
    task.filename = source_path
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return unreal.EditorAssetLibrary.load_asset(dest_path + "/" + dest_name)


def set_property_quietly(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
        return True
    except Exception as exc:  # property name differs across UE versions
        unreal.log_warning(
            "GOTHIC_IMPORT could not set %s=%s (%s)" % (prop, value, exc)
        )
        return False


def configure_texture(texture, kind):
    if texture is None:
        return
    if kind == "Normal":
        set_property_quietly(
            texture,
            "compression_settings",
            unreal.TextureCompressionSettings.TC_NORMALMAP,
        )
        set_property_quietly(texture, "srgb", False)
        # ZScript already baked FlipG for UE DirectX convention;
        # do not flip again on import.
        set_property_quietly(texture, "flip_green_channel", False)
    elif kind == "Relief":
        # RGBA UI sprite from make_gothic_relief_sprites.py: sRGB color
        # with alpha cut from the baked height.
        set_property_quietly(texture, "srgb", True)
    elif kind == "Height":
        set_property_quietly(texture, "srgb", False)
        grayscale = getattr(unreal.TextureCompressionSettings, "TC_GRAYSCALE", None)
        if grayscale is not None:
            set_property_quietly(texture, "compression_settings", grayscale)
    ui_group = getattr(unreal.TextureGroup, "TEXTUREGROUP_UI", None)
    if ui_group is not None:
        set_property_quietly(texture, "lod_group", ui_group)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)


def main():
    unreal.log("GOTHIC_IMPORT source dir: " + SOURCE_DIR)
    if not os.path.isdir(SOURCE_DIR):
        unreal.log_error(
            "GOTHIC_IMPORT source dir missing. Run the ZBrush export first "
            "(Tools/ZBrush/README.md), then re-run this script."
        )
        return

    imported = []
    missing = []
    for motif in MOTIFS:
        for kind in MAP_KINDS:
            base_name = "T_Gothic_%s_%s" % (motif, kind)
            source = find_source(base_name)
            if source is None:
                missing.append(base_name)
                continue
            texture = import_asset(source, DEST, base_name)
            configure_texture(texture, kind)
            imported.append(DEST + "/" + base_name)
            unreal.log("GOTHIC_IMPORT ok " + DEST + "/" + base_name)

    for motif in RELIEF_ONLY:
        base_name = "T_Gothic_%s_Relief" % motif
        source = find_source(base_name)
        if source is None:
            missing.append(base_name)
            continue
        texture = import_asset(source, DEST, base_name)
        configure_texture(texture, "Relief")
        imported.append(DEST + "/" + base_name)
        unreal.log("GOTHIC_IMPORT ok " + DEST + "/" + base_name)

    if IMPORT_MESHES:
        for motif in MOTIFS:
            for suffix in ["_Low", "_High"]:
                mesh_name = motif + suffix
                source = os.path.join(SOURCE_DIR, mesh_name + ".obj")
                if not os.path.isfile(source):
                    missing.append(mesh_name + ".obj")
                    continue
                import_asset(source, MESH_DEST, "SM_Gothic_" + mesh_name)
                imported.append(MESH_DEST + "/SM_Gothic_" + mesh_name)
                unreal.log("GOTHIC_IMPORT ok " + MESH_DEST + "/SM_Gothic_" + mesh_name)

    if missing:
        unreal.log_warning(
            "GOTHIC_IMPORT missing (not exported yet): " + ", ".join(missing)
        )
    unreal.log(
        "GOTHIC_IMPORT DONE imported=%d missing=%d" % (len(imported), len(missing))
    )


main()
