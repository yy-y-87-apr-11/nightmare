"""Western real-texture ground materials (local only).

PIE 2026-12-25: procedural world-noise ground read as smooth
asphalt and clashed with the western timber scene. These materials
sample the WesterTown pack's own dirt / floor-plank / rock textures
in world XY (no scaled-cube UV tiling), tinted to the scene palette
with large-scale macro variation. They reference Fab textures, so
they live in /Game/Art/Materials/WesternLocal (gitignored, agent
clone only); runtime falls back to procedural materials elsewhere.
"""
import unreal

DEST = "/Game/Art/Materials/WesternLocal"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def fresh(name):
    path = DEST + "/" + name
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    mat = asset_tools.create_asset(name, DEST, unreal.Material,
                                   unreal.MaterialFactoryNew())
    for flag in ("used_with_instanced_static_meshes",
                 "used_with_static_mesh", "used_with_nanite"):
        try:
            mat.set_editor_property(flag, True)
        except Exception as exc:
            unreal.log_warning("WESTERN GROUND flag %s: %s" % (flag, exc))
    return mat


def const(mat, v, x, y):
    n = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, x, y)
    n.set_editor_property("r", v)
    return n


def const3(mat, rgb, x, y):
    n = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant3Vector, x, y)
    n.set_editor_property("constant", unreal.LinearColor(*rgb, 1.0))
    return n


def binary(mat, cls, a, a_out, b, b_out, x, y):
    n = mel.create_material_expression(mat, cls, x, y)
    mel.connect_material_expressions(a, a_out, n, "A")
    mel.connect_material_expressions(b, b_out, n, "B")
    return n


def mask(mat, node, channel, x, y):
    n = mel.create_material_expression(
        mat, unreal.MaterialExpressionComponentMask, x, y)
    for ch in ("r", "g", "b", "a"):
        try:
            n.set_editor_property(ch, ch == channel)
        except Exception:
            pass
    mel.connect_material_expressions(node, "", n, "")
    return n


def world_uv(mat, tile_cm, x, y):
    """World XY -> UV, one texture tile per tile_cm centimetres."""
    world = mel.create_material_expression(
        mat, unreal.MaterialExpressionWorldPosition, x, y)
    scaled = binary(mat, unreal.MaterialExpressionMultiply, world, "",
                    const(mat, 1.0 / tile_cm, x, y + 120), "", x + 160, y)
    append = mel.create_material_expression(
        mat, unreal.MaterialExpressionAppendVector, x + 480, y)
    mel.connect_material_expressions(
        mask(mat, scaled, "r", x + 320, y - 60), "", append, "A")
    mel.connect_material_expressions(
        mask(mat, scaled, "g", x + 320, y + 60), "", append, "B")
    return append


def sample(mat, tex_path, uv, x, y, normal=False):
    tex = lib.load_asset(tex_path)
    if not tex:
        unreal.log_warning("WESTERN GROUND missing texture " + tex_path)
        return None
    # VRAM guard: cap ground textures at 1024 (PIE VRAM over budget).
    try:
        tex.set_editor_property("max_texture_size", 1024)
    except Exception:
        pass
    n = mel.create_material_expression(
        mat, unreal.MaterialExpressionTextureSample, x, y)
    n.set_editor_property("texture", tex)
    if normal:
        n.set_editor_property(
            "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(uv, "", n, "UVs")
    return n


def macro(mat, x, y):
    world = mel.create_material_expression(
        mat, unreal.MaterialExpressionWorldPosition, x, y)
    pos = binary(mat, unreal.MaterialExpressionMultiply, world, "",
                 const(mat, 0.0011, x, y + 120), "", x + 160, y)
    noise = mel.create_material_expression(
        mat, unreal.MaterialExpressionNoise, x + 320, y)
    noise.set_editor_property("scale", 1.0)
    noise.set_editor_property("quality", 3)
    try:
        noise.set_editor_property("output_min", 0.0)
        noise.set_editor_property("output_max", 1.0)
    except Exception:
        pass
    mel.connect_material_expressions(pos, "", noise, "Position")
    # 0.72 .. 1.08 large patchiness so tiling never reads as a grid.
    scaled = binary(mat, unreal.MaterialExpressionMultiply, noise, "",
                    const(mat, 0.36, x + 480, y + 120), "", x + 640, y)
    return binary(mat, unreal.MaterialExpressionAdd, scaled, "",
                  const(mat, 0.72, x + 640, y + 120), "", x + 800, y)


def make(name, bc, normal, tile_cm, tint, roughness):
    mat = fresh(name)
    uv = world_uv(mat, tile_cm, -1100, -300)
    base = sample(mat, bc, uv, -420, -300)
    if base:
        tinted = binary(mat, unreal.MaterialExpressionMultiply, base, "RGB",
                        const3(mat, tint, -420, -120), "", -220, -300)
        varied = binary(mat, unreal.MaterialExpressionMultiply, tinted, "",
                        macro(mat, -1100, 220), "", 60, -300)
        mel.connect_material_property(
            varied, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if normal:
        n = sample(mat, normal, uv, -420, 40, normal=True)
        if n:
            mel.connect_material_property(
                n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(
        const(mat, roughness, -220, 220), "",
        unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    lib.save_asset(DEST + "/" + name)
    unreal.log("WESTERN GROUND DONE " + DEST + "/" + name)


WT = "/Game/WesterTown/Textures"
make("M_WesternDirtWorld",
     WT + "/Nature/Ground/T_Dust_BC", WT + "/Nature/Ground/T_Dust_N",
     520.0, (0.85, 0.68, 0.48), 0.97)
make("M_WesternStreetWorld",
     WT + "/Nature/Ground/T_Dust_BC", WT + "/Nature/Ground/T_Tiling_Ground_N",
     460.0, (0.58, 0.50, 0.40), 0.95)
make("M_WesternPathWorld",
     WT + "/Nature/Ground/T_Dust_BC", WT + "/Nature/Ground/T_Generic_Dirt_N",
     480.0, (0.75, 0.61, 0.44), 0.97)
make("M_WesternWoodWorld",
     WT + "/Structure/Tiling/T_FloorPlanks_BC",
     WT + "/Structure/Tiling/T_FloorPlanks_N",
     620.0, (0.80, 0.65, 0.48), 0.94)
unreal.log("WESTERN GROUND ALL DONE")
