"""Build UI-domain twins of the Megascans blood decal sets.

Possession-vein HUD remix: the scanned Blood Stain / Hand Smear /
High Velocity Blood Spatter textures (already imported agent-local
by Scripts/import_fablibrary_decals.py into
/Game/Art/Decals/Megascans/Textures, gitignored) get UI materials
in /Game/Art/Decals/Megascans/UI so UMG can patch them around the
screen edges. BaseColor is tinted up (the scan is near-black) and
Opacity drives alpha, so patches keep their natural splatter /
smear silhouettes instead of rectangular blocks.

Run headless as nightmare-agent after the decal import. Materials
are seeded in Scripts/package_seeds.txt for cooking; the HUD falls
back to layered red borders when they are missing.
"""
import unreal

SRC = "/Game/Art/Decals/Megascans/Textures"
DEST = "/Game/Art/Decals/Megascans/UI"
SETS = {
    # material suffix -> (texture suffix, opacity scale)
    "Stain": ("BloodStain", 0.95),
    "Hand": ("HandSmear", 0.95),
    "Spatter": ("BloodSpatter", 0.90),
}

# The gitignored Megascans folder may be absent from the cached
# asset registry in a headless commandlet; force a scan first.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(
    ["/Game/Art/Decals/Megascans"], True)

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def sample(mat, tex, y, sampler=None):
    node = mel.create_material_expression(
        mat, unreal.MaterialExpressionTextureSample, -460, y)
    node.set_editor_property("texture", tex)
    if sampler:
        try:
            node.set_editor_property("sampler_type", sampler)
        except Exception as exc:
            unreal.log_warning("VEINUI sampler %s" % exc)
    return node


for suffix, (tex_suffix, opacity_scale) in SETS.items():
    def load_tex(name):
        for path in ("%s/%s.%s" % (SRC, name, name), "%s/%s" % (SRC, name)):
            tex = lib.load_asset(path)
            if tex:
                return tex
        return None
    base = load_tex("T_Mega%s_BaseColor" % tex_suffix)
    opac = load_tex("T_Mega%s_Opacity" % tex_suffix)
    if not base or not opac:
        unreal.log_error(
            "VEINUI source textures missing for %s (run "
            "import_fablibrary_decals.py first)" % tex_suffix)
        continue
    mat_name = "M_PossessionVein" + suffix
    mat_path = DEST + "/" + mat_name
    if lib.does_asset_exist(mat_path):
        # Rebuild in place: delete+recreate in one session fails
        # while the HUD references the material.
        mat = lib.load_asset(mat_path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = asset_tools.create_asset(
            mat_name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property(
        "material_domain", unreal.MaterialDomain.MD_UI)
    mat.set_editor_property(
        "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # Final colour: the scanned base is near-black, so use its
    # luminance only as variation over a wet-blood red ramp:
    # colour = blood * (0.45 + base.R * 1.8). The scanned opacity
    # mask below keeps the natural splatter/smear silhouette.
    node = sample(mat, base, -300)
    lift = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -460, -140)
    lift.set_editor_property("r", 1.8)
    lmul = mel.create_material_expression(
        mat, unreal.MaterialExpressionMultiply, -300, -300)
    mel.connect_material_expressions(node, "R", lmul, "A")
    mel.connect_material_expressions(lift, "", lmul, "B")
    floor = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -460, 20)
    floor.set_editor_property("r", 0.45)
    ladd = mel.create_material_expression(
        mat, unreal.MaterialExpressionAdd, -160, -300)
    mel.connect_material_expressions(lmul, "", ladd, "A")
    mel.connect_material_expressions(floor, "", ladd, "B")
    blood = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant3Vector, -460, -460)
    blood.set_editor_property(
        "constant", unreal.LinearColor(0.46, 0.026, 0.023, 1.0))
    mul = mel.create_material_expression(
        mat, unreal.MaterialExpressionMultiply, -40, -300)
    mel.connect_material_expressions(blood, "", mul, "A")
    mel.connect_material_expressions(ladd, "", mul, "B")
    mel.connect_material_property(
        mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Alpha from the scanned opacity mask.
    onode = sample(mat, opac, -60,
                   unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    scale = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -460, 90)
    scale.set_editor_property("r", opacity_scale)
    omul = mel.create_material_expression(
        mat, unreal.MaterialExpressionMultiply, -200, -60)
    mel.connect_material_expressions(onode, "R", omul, "A")
    mel.connect_material_expressions(scale, "", omul, "B")
    mel.connect_material_property(
        omul, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    lib.save_asset(mat_path)
    unreal.log("VEINUI MATERIAL DONE " + mat_path)

unreal.log("VEINUI ALL DONE")
