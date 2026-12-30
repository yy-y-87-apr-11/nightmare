"""Import Creeping Veins Vignette flipbook + build UI material.

Source: ParticleFX Studio "Creeping Veins Vignette" free download
(commercial use, no credit required), 120 frames @30fps, 11x11 grid.
The processed sheet (Content/UI/CreepingVeins/T_CreepingVeinsSheet.png,
cell 512x363, bottom-left alpha masked sparse for the HUD zone, alpha
scaled 0.88) is imported to /Game/UI/CreepingVeins and a UI-domain
translucent material M_CreepingVeins samples it as a flipbook driven
by the scalar parameter "Frame" (0..119), set per-tick from
UNightmareHudWidget. Replaces the Megascans remix patches.

Run headless as nightmare-agent:
  UnrealEditor-Cmd Nightmare.uproject -run=pythonscript
    -script="Scripts/import_creeping_veins.py" -unattended -nop4
"""
import os

import unreal

DEST = "/Game/UI/CreepingVeins"
TEX_NAME = "T_CreepingVeinsSheet"
MAT_NAME = "M_CreepingVeins"
COLS = 11.0
ROWS = 11.0

project_dir = unreal.Paths.project_dir()
src_png = os.path.join(
    project_dir, "Content", "UI", "CreepingVeins",
    "T_CreepingVeinsSheet.png")
unreal.log("CREEPING source " + src_png)
if not os.path.exists(src_png):
    unreal.log_error("CREEPING source png missing")
    raise SystemExit(1)

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# --- import texture (reimport in place when it already exists) ---
task = unreal.AssetImportTask()
task.filename = src_png
task.destination_path = DEST
task.destination_name = TEX_NAME
task.automated = True
task.replace_existing = True
task.save = True
asset_tools.import_asset_tasks([task])
tex = lib.load_asset("%s/%s.%s" % (DEST, TEX_NAME, TEX_NAME))
if not tex:
    unreal.log_error("CREEPING texture import failed")
    raise SystemExit(1)
# UI overlay: no mips (flipbook cell bleeding), sRGB colour+alpha.
tex.set_editor_property("mip_gen_settings",
                        unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tex.set_editor_property("compression_settings",
                        unreal.TextureCompressionSettings.TC_DEFAULT)
tex.set_editor_property("srgb", True)
lib.save_asset("%s/%s" % (DEST, TEX_NAME))
unreal.log("CREEPING texture ok %s" % tex.get_name())

# --- material ---
mat_path = DEST + "/" + MAT_NAME
if lib.does_asset_exist(mat_path):
    mat = lib.load_asset(mat_path)
    mel.delete_all_material_expressions(mat)
else:
    mat = asset_tools.create_asset(
        MAT_NAME, DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)


def expr(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def const(value, x, y):
    node = expr(unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def binary(cls, a, a_out, b, b_out, x, y):
    node = expr(cls, x, y)
    mel.connect_material_expressions(a, a_out, node, "A")
    mel.connect_material_expressions(b, b_out, node, "B")
    return node


# Frame scalar parameter (0..119), driven from HUD tick at 30fps.
frame = expr(unreal.MaterialExpressionScalarParameter, -900, -300)
frame.set_editor_property("parameter_name", "Frame")
frame.set_editor_property("default_value", 60.0)

cols = const(COLS, -900, -140)
col = binary(unreal.MaterialExpressionFmod, frame, "", cols, "", -700, -300)
row_div = binary(unreal.MaterialExpressionDivide, frame, "", cols, "",
                 -700, -160)
row = expr(unreal.MaterialExpressionFloor, -560, -160)
assert mel.connect_material_expressions(row_div, "", row, "")

cell = expr(unreal.MaterialExpressionAppendVector, -420, -260)
mel.connect_material_expressions(col, "", cell, "A")
mel.connect_material_expressions(row, "", cell, "B")

# Inset UV by ~1 texel of the 512x363 cell to avoid neighbour bleed.
texcoord = expr(unreal.MaterialExpressionTextureCoordinate, -900, 60)
inset_scale = expr(unreal.MaterialExpressionConstant2Vector, -900, 200)
inset_scale.set_editor_property("r", 1.0 - 2.0 / 512.0)
inset_scale.set_editor_property("g", 1.0 - 2.0 / 363.0)
inset_off = expr(unreal.MaterialExpressionConstant2Vector, -900, 320)
inset_off.set_editor_property("r", 1.0 / 512.0)
inset_off.set_editor_property("g", 1.0 / 363.0)
uv_scaled = binary(unreal.MaterialExpressionMultiply, texcoord, "",
                   inset_scale, "", -700, 60)
uv_inset = binary(unreal.MaterialExpressionAdd, uv_scaled, "",
                  inset_off, "", -560, 60)

uv_cell = binary(unreal.MaterialExpressionAdd, uv_inset, "", cell, "",
                 -300, -60)
grid = expr(unreal.MaterialExpressionConstant2Vector, -420, 120)
grid.set_editor_property("r", COLS)
grid.set_editor_property("g", ROWS)
uv = binary(unreal.MaterialExpressionDivide, uv_cell, "", grid, "",
            -160, -60)

sample = expr(unreal.MaterialExpressionTextureSample, 40, -60)
sample.set_editor_property("texture", tex)
sample.set_editor_property(
    "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
mel.connect_material_expressions(uv, "", sample, "UVs")
mel.connect_material_property(sample, "RGB",
                              unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(sample, "A",
                              unreal.MaterialProperty.MP_OPACITY)

mel.recompile_material(mat)
lib.save_asset(mat_path)
unreal.log("CREEPING material ok " + mat_path)
unreal.log("CREEPING ALL DONE")
