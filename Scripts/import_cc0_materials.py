"""Import CC0 PBR textures (ambientCG) and build tiling materials.

Run headless as nightmare-agent:
  UnrealEditor-Cmd.exe Nightmare.uproject -run=pythonscript -script="Scripts/import_cc0_materials.py"
Textures are read from ThirdParty/CC0/<Asset>/<Asset>_1K-JPG_*.jpg next to the project.
Materials land in /Game/Art/Materials/M_<Asset>.
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
CC0_DIR = os.path.join(PROJECT_DIR, "ThirdParty", "CC0")
DEST = "/Game/Art/Materials"
ASSETS = ["Asphalt025C", "Concrete034", "Bricks059", "MetalPlates013", "PaintedMetal004"]
TILING = {"Asphalt025C": 10.0, "Concrete034": 4.0, "Bricks059": 3.0, "MetalPlates013": 4.0, "PaintedMetal004": 3.0}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary


def import_texture(path, name):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST + "/Textures"
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    return editor_asset_lib.load_asset(DEST + "/Textures/" + name)


def make_material(asset_id):
    folder = os.path.join(CC0_DIR, asset_id)
    prefix = os.path.join(folder, asset_id + "_1K-JPG_")
    color = import_texture(prefix + "Color.jpg", "T_" + asset_id + "_Color")
    normal = import_texture(prefix + "NormalDX.jpg", "T_" + asset_id + "_Normal")
    rough = import_texture(prefix + "Roughness.jpg", "T_" + asset_id + "_Roughness")
    if normal:
        normal.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    if rough:
        rough.set_editor_property("srgb", False)

    mat_name = "M_" + asset_id
    mat_path = DEST + "/" + mat_name
    if editor_asset_lib.does_asset_exist(mat_path):
        editor_asset_lib.delete_asset(mat_path)
    material = asset_tools.create_asset(mat_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary

    coord = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -800, 0)
    multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -600, 0)
    const = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -800, 200)
    const.set_editor_property("r", TILING[asset_id])
    mel.connect_material_expressions(coord, "", multiply, "A")
    mel.connect_material_expressions(const, "", multiply, "B")

    def sample(tex, y, sampler_type=None):
        node = mel.create_material_expression(material, unreal.MaterialExpressionTextureSample, -350, y)
        node.set_editor_property("texture", tex)
        if sampler_type:
            node.set_editor_property("sampler_type", sampler_type)
        mel.connect_material_expressions(multiply, "", node, "UVs")
        return node

    if color:
        node = sample(color, -200)
        bright = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -150, -200)
        bright_const = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -150, -80)
        bright_const.set_editor_property("r", 2.2)
        mel.connect_material_expressions(node, "RGB", bright, "A")
        mel.connect_material_expressions(bright_const, "", bright, "B")
        mel.connect_material_property(bright, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if normal:
        node = sample(normal, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_property(node, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough_const = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -350, 200)
    rough_const.set_editor_property("r", 0.9)
    mel.connect_material_property(rough_const, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(material)
    editor_asset_lib.save_asset(mat_path)
    unreal.log("CC0 MATERIAL DONE " + mat_path)


for asset_id in ASSETS:
    make_material(asset_id)
unreal.log("CC0 IMPORT ALL DONE")
