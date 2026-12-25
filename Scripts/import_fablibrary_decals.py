"""Import FabLibrary decals (agent-local only, never public repo).

- Megascans Texture Sets (Fab Standard License) from
  D:/DDD/agent/FabLibrary/<asset>/..._2k/*.jpg -> deferred decal
  materials in /Game/Art/Decals/Megascans (gitignored).
- 20 Free Dirt & Grime Decals: bounded copy already placed under
  Content/DirtGrimeFree (Instances/Materials/Textures only, no demo
  maps/showcase); here we cap texture size at 2048 and export BC
  thumbnails for family identification.
Run headless as nightmare-agent via run_fablibrary_import.ps1.
"""
import glob
import os
import unreal

FAB = r"D:\DDD\agent\FabLibrary"
DEST = "/Game/Art/Decals/Megascans"
SETS = {
    "BloodStain": ("Blood Stain-b28be71e", "Blood_Stain_sg3bdgoc_2K"),
    "HandSmear": ("Hand Smear-c7c2c077", "Hand_Smear_se0wefxp_2K"),
    "BloodSpatter": ("High Velocity Blood Spatter-d46a6c4f",
                     "High_Velocity_Blood_Spatter_sfjjcfzp_2K"),
}
# Restrained default opacity per set (scanned blood is strong).
OPACITY_SCALE = {"BloodStain": 0.85, "HandSmear": 0.8, "BloodSpatter": 0.75}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def import_tex(path, name, srgb, compression=None):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST + "/Textures"
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    tex = lib.load_asset(DEST + "/Textures/" + name)
    if not tex:
        unreal.log_error("FABDECAL texture import failed " + path)
        return None
    tex.set_editor_property("srgb", srgb)
    try:
        tex.set_editor_property("max_texture_size", 1024)
    except Exception as exc:
        unreal.log_warning("FABDECAL max_texture_size %s" % exc)
    if compression:
        try:
            tex.set_editor_property("compression_settings", compression)
        except Exception as exc:
            unreal.log_warning("FABDECAL compression %s" % exc)
    lib.save_asset(tex.get_path_name().split(".")[0])
    return tex


def sample(mat, tex, y, sampler=None):
    node = mel.create_material_expression(
        mat, unreal.MaterialExpressionTextureSample, -460, y)
    node.set_editor_property("texture", tex)
    if sampler:
        try:
            node.set_editor_property("sampler_type", sampler)
        except Exception as exc:
            unreal.log_warning("FABDECAL sampler %s" % exc)
    return node


for suffix, (folder, prefix) in SETS.items():
    hits = glob.glob(os.path.join(FAB, folder, "*", prefix + "_BaseColor.jpg"))
    if not hits:
        unreal.log_error("FABDECAL source missing " + folder)
        continue
    src_dir = os.path.dirname(hits[0])
    base = import_tex(os.path.join(src_dir, prefix + "_BaseColor.jpg"),
                      "T_Mega" + suffix + "_BaseColor", True)
    opac = import_tex(os.path.join(src_dir, prefix + "_Opacity.jpg"),
                      "T_Mega" + suffix + "_Opacity", False,
                      unreal.TextureCompressionSettings.TC_GRAYSCALE)
    rough = import_tex(os.path.join(src_dir, prefix + "_Roughness.jpg"),
                       "T_Mega" + suffix + "_Roughness", False,
                       unreal.TextureCompressionSettings.TC_GRAYSCALE)
    normal = import_tex(os.path.join(src_dir, prefix + "_Normal.jpg"),
                        "T_Mega" + suffix + "_Normal", False,
                        unreal.TextureCompressionSettings.TC_NORMALMAP)
    mat_name = "M_Mega" + suffix
    mat_path = DEST + "/" + mat_name
    if lib.does_asset_exist(mat_path):
        lib.delete_asset(mat_path)
    mat = asset_tools.create_asset(
        mat_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property(
        "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    try:
        mat.set_editor_property(
            "decal_blend_mode", unreal.DecalBlendMode.DBM_TRANSLUCENT)
    except Exception as exc:
        unreal.log_warning("FABDECAL decal_blend_mode default kept: " + str(exc))
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    if base:
        node = sample(mat, base, -300)
        mel.connect_material_property(
            node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    if opac:
        node = sample(mat, opac, -60,
                      unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
        scale = mel.create_material_expression(
            mat, unreal.MaterialExpressionScalarParameter, -460, 90)
        scale.set_editor_property("parameter_name", "OpacityScale")
        scale.set_editor_property("default_value", OPACITY_SCALE[suffix])
        mul = mel.create_material_expression(
            mat, unreal.MaterialExpressionMultiply, -200, -60)
        mel.connect_material_expressions(node, "R", mul, "A")
        mel.connect_material_expressions(scale, "", mul, "B")
        mel.connect_material_property(
            mul, "", unreal.MaterialProperty.MP_OPACITY)
    if rough:
        node = sample(mat, rough, 220,
                      unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
        mel.connect_material_property(
            node, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    if normal:
        node = sample(mat, normal, 420,
                      unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_property(
            node, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(mat)
    lib.save_asset(mat_path)
    unreal.log("FABDECAL MATERIAL DONE " + mat_path)
    # Surface-translucent twin for wall planes (deferred decals do
    # not show on WesterTown pack walls in PIE 2026-12-25).
    surf_name = mat_name + "_Surface"
    surf_path = DEST + "/" + surf_name
    if lib.does_asset_exist(surf_path):
        lib.delete_asset(surf_path)
    surf = asset_tools.create_asset(
        surf_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    surf.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    surf.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    try:
        surf.set_editor_property("two_sided", True)
    except Exception:
        pass
    if base:
        node = sample(surf, base, -300)
        tint = mel.create_material_expression(surf, unreal.MaterialExpressionConstant3Vector, -460, -140)
        tint.set_editor_property("constant", unreal.LinearColor(2.4, 0.55, 0.45, 1.0))  # HDR lift: scan is near-black
        mul = mel.create_material_expression(surf, unreal.MaterialExpressionMultiply, -200, -300)
        mel.connect_material_expressions(node, "RGB", mul, "A")
        mel.connect_material_expressions(tint, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if opac:
        node = sample(surf, opac, -60, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
        scale = mel.create_material_expression(surf, unreal.MaterialExpressionConstant, -460, 90)
        scale.set_editor_property("r", 0.85 if suffix == "HandSmear" else 0.90)
        mul = mel.create_material_expression(surf, unreal.MaterialExpressionMultiply, -200, -60)
        mel.connect_material_expressions(node, "R", mul, "A")
        mel.connect_material_expressions(scale, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_OPACITY)
    # Faint emissive through the opacity mask: fog at ~10m washed the
    # lit blood out entirely in PIE; this keeps it findable, not glowing.
    if opac:
        enode = sample(surf, opac, -60, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
        ecol = mel.create_material_expression(surf, unreal.MaterialExpressionConstant3Vector, -460, 420)
        ecol.set_editor_property("constant", unreal.LinearColor(0.30, 0.025, 0.02, 1.0))
        emul = mel.create_material_expression(surf, unreal.MaterialExpressionMultiply, -200, 420)
        mel.connect_material_expressions(enode, "R", emul, "A")
        mel.connect_material_expressions(ecol, "", emul, "B")
        mel.connect_material_property(emul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Wet sheen so lantern light catches the blood naturally.
    rough = mel.create_material_expression(surf, unreal.MaterialExpressionConstant, -460, 240)
    rough.set_editor_property("r", 0.38)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if normal:
        node = sample(surf, normal, 420, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_property(node, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(surf)
    lib.save_asset(surf_path)
    unreal.log("FABDECAL SURFACE DONE " + surf_path)

# Dirt & Grime: cap textures, export BC thumbnails for identification.
thumb_dir = os.path.join(unreal.Paths.project_dir(), "Saved",
                         "LoopEngineering", "dirt_thumbs")
os.makedirs(thumb_dir, exist_ok=True)
capped = 0
for asset_path in lib.list_assets("/Game/DirtGrimeFree/Textures",
                                  recursive=True):
    tex = lib.load_asset(asset_path)
    if not tex:
        continue
    try:
        tex.set_editor_property("max_texture_size", 1024)
        capped += 1
    except Exception as exc:
        unreal.log_warning("FABDECAL dirt cap %s %s" % (asset_path, exc))
    lib.save_asset(asset_path.split(".")[0])
    if asset_path.rsplit("_", 1)[-1].startswith("BC"):
        name = asset_path.split("/")[-1].split(".")[0]
        task = unreal.AssetExportTask()
        task.object = tex
        task.filename = os.path.join(thumb_dir, name + ".png")
        task.automated = True
        task.replace_identical = True
        task.prompt = False
        unreal.Exporter.run_asset_export_task(task)
unreal.log("FABDECAL dirt textures capped=%d thumbs=%s" % (capped, thumb_dir))
unreal.log("FABDECAL IMPORT ALL DONE")
