"""Ground-detail materials: stain decal/surface, puddle, wet soil.

Original procedural materials (no external assets), created headless:
  UnrealEditor-Cmd.exe Nightmare.uproject -run=pythonscript -script="Scripts/import_ground_detail_materials.py"
Materials land in /Game/Art/Materials. Runtime code in
NightmareArtSubsystem loads them by path and degrades to flat colour
discs when missing, so a fresh clone without this import still runs.
"""
import unreal

DEST = "/Game/Art/Materials"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def fresh_material(name):
    path = DEST + "/" + name
    if editor_asset_lib.does_asset_exist(path):
        editor_asset_lib.delete_asset(path)
    material = asset_tools.create_asset(name, DEST, unreal.Material,
                                        unreal.MaterialFactoryNew())
    # Runtime assigns these to ISM scatter and scaled basic-shape
    # cubes; without the usage flags UE falls back to the default
    # checkerboard material in game (PIE 2026-12-23 root cause).
    for flag in ("used_with_instanced_static_meshes",
                 "used_with_static_mesh", "used_with_nanite"):
        try:
            material.set_editor_property(flag, True)
        except Exception as exc:
            unreal.log_warning("GROUND DETAIL usage flag %s: %s" % (flag, exc))
    return material


def const(material, value, x, y):
    node = mel.create_material_expression(
        material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def const3(material, rgb, x, y):
    node = mel.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, x, y)
    node.set_editor_property(
        "constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    return node


def binary(material, cls, a, a_out, b, b_out, x, y):
    node = mel.create_material_expression(material, cls, x, y)
    if not mel.connect_material_expressions(a, a_out, node, "A"):
        unreal.log_warning("GROUND DETAIL connect A failed on %s" % cls)
    if not mel.connect_material_expressions(b, b_out, node, "B"):
        unreal.log_warning("GROUND DETAIL connect B failed on %s" % cls)
    return node


def _mask(material, node, channel, x, y):
    mask = mel.create_material_expression(
        material, unreal.MaterialExpressionComponentMask, x, y)
    for ch in ("r", "g", "b", "a"):
        try:
            mask.set_editor_property(ch, ch == channel)
        except Exception as exc:
            unreal.log_warning("GROUND DETAIL mask %s: %s" % (ch, exc))
    if not mel.connect_material_expressions(node, "", mask, ""):
        unreal.log_warning("GROUND DETAIL connect ComponentMask.Input failed")
    return mask


def radial_alpha(material, strength):
    """Soft radial falloff broken up by noise: 1 at centre, 0 at edge.

    Built only from node types proven to compile in game here
    (Subtract/Multiply/Add/Min/Max/world-noise, as in the soil
    material). DotProduct/OneMinus/Power/Constant2Vector versions
    of this graph failed shader compile and rendered as the UE
    default checkerboard (2026-12-23 r1-r3)."""
    coord = mel.create_material_expression(
        material, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    squares = []
    for i, channel in enumerate(("r", "g")):
        centred = binary(material, unreal.MaterialExpressionSubtract,
                         _mask(material, coord, channel, -760, i * 160), "",
                         const(material, 0.5, -760, i * 160 + 90), "",
                         -600, i * 160)
        squares.append(binary(material, unreal.MaterialExpressionMultiply,
                              centred, "", centred, "", -440, i * 160))
    dist2 = binary(material, unreal.MaterialExpressionAdd,
                   squares[0], "", squares[1], "", -300, 80)
    # alpha0 = clamp(1 - 4*dist2)
    falloff = binary(material, unreal.MaterialExpressionMultiply,
                     dist2, "", const(material, -4.0, -300, 260), "", -160, 80)
    falloff = binary(material, unreal.MaterialExpressionAdd,
                     falloff, "", const(material, 1.0, -160, 260), "", -20, 80)
    clamped = binary(material, unreal.MaterialExpressionMax,
                     falloff, "", const(material, 0.0, -20, 260), "", 120, 80)
    clamped = binary(material, unreal.MaterialExpressionMin,
                     clamped, "", const(material, 1.0, 120, 260), "", 260, 80)
    # smoothstep polynomial a*a*(3-2a), arithmetic only
    curve = binary(material, unreal.MaterialExpressionMultiply,
                   clamped, "", const(material, -2.0, 260, 260), "", 400, 80)
    curve = binary(material, unreal.MaterialExpressionAdd,
                   curve, "", const(material, 3.0, 400, 260), "", 540, 80)
    smooth = binary(material, unreal.MaterialExpressionMultiply,
                    clamped, "", clamped, "", 400, -80)
    smooth = binary(material, unreal.MaterialExpressionMultiply,
                    smooth, "", curve, "", 680, 0)
    noise = world_noise(material, 0.008, -360, 520, quality=2)
    breakup = binary(material, unreal.MaterialExpressionMultiply,
                     noise, "", const(material, 0.45, -200, 660), "", -60, 520)
    breakup = binary(material, unreal.MaterialExpressionAdd,
                     breakup, "", const(material, 0.62, -60, 660), "", 80, 520)
    alpha = binary(material, unreal.MaterialExpressionMultiply,
                   smooth, "", breakup, "", 820, 120)
    alpha = binary(material, unreal.MaterialExpressionMultiply,
                   alpha, "", const(material, strength, 820, 300), "", 960, 120)
    return alpha

def make_stain(name, decal, rgb, strength, roughness):
    material = fresh_material(name)
    if decal:
        material.set_editor_property(
            "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
        try:
            material.set_editor_property(
                "decal_blend_mode", unreal.DecalBlendMode.DBM_TRANSLUCENT)
        except Exception as exc:  # UE5.8: property protected; default is Translucent
            unreal.log_warning("GROUND DETAIL decal_blend_mode default kept: " + str(exc))
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("two_sided", True)
    base = const3(material, rgb, -200, -300)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    alpha = radial_alpha(material, strength)
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    rough = const(material, roughness, -200, 600)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    editor_asset_lib.save_asset(DEST + "/" + name)
    unreal.log("GROUND DETAIL MATERIAL DONE " + DEST + "/" + name)


def make_puddle():
    material = fresh_material("M_GroundPuddle")
    base = const3(material, (0.012, 0.02, 0.028), -200, -300)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # Near-mirror water: moon/lantern specular streaks sell the puddle
    # in fog where diffuse detail is washed out.
    rough = const(material, 0.05, -200, 0)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal = const(material, 0.0, -200, 160)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    spec = const(material, 1.0, -200, 320)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(material)
    editor_asset_lib.save_asset(DEST + "/M_GroundPuddle")
    unreal.log("GROUND DETAIL MATERIAL DONE " + DEST + "/M_GroundPuddle")


def make_turf():
    """Dry grass turf patch, rebuilt for visibility (PIE 2026-12-23:
    user could not see the grass at all). Bright straw/olive over
    dark soil gaps, anisotropic blade streaks, masked blend so
    patches depth-sort cleanly over the ground, and an emissive
    lift so the low-saturation night grade cannot swallow it."""
    material = fresh_material("M_DryGrassTurf")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("opacity_mask_clip_value", 0.18)
    material.set_editor_property("two_sided", True)
    # Blade streaks: stretch noise along one axis.
    coord = mel.create_material_expression(
        material, unreal.MaterialExpressionTextureCoordinate, -1020, -420)
    stretch = mel.create_material_expression(
        material, unreal.MaterialExpressionConstant2Vector, -1020, -260)
    stretch.set_editor_property("r", 26.0)
    stretch.set_editor_property("g", 4.0)
    streak_pos = binary(material, unreal.MaterialExpressionMultiply,
                        coord, "", stretch, "", -860, -420)
    append = mel.create_material_expression(
        material, unreal.MaterialExpressionAppendVector, -720, -420)
    mel.connect_material_expressions(streak_pos, "", append, "A")
    mel.connect_material_expressions(
        const(material, 0.0, -720, -280), "", append, "B")
    streaks = mel.create_material_expression(
        material, unreal.MaterialExpressionNoise, -560, -420)
    streaks.set_editor_property("scale", 1.0)
    streaks.set_editor_property("quality", 3)
    try:
        streaks.set_editor_property("output_min", 0.0)
        streaks.set_editor_property("output_max", 1.0)
    except Exception:
        pass
    mel.connect_material_expressions(append, "", streaks, "Position")
    patch = world_noise(material, 0.006, -560, -120, quality=2)
    # Dark soil gaps -> olive -> bright straw blade tips.
    base = lerp_node(material,
                     const3(material, (0.11, 0.09, 0.045), -360, -560),
                     const3(material, (0.17, 0.21, 0.06), -360, -440),
                     patch, -160, -500)
    straw_mask = threshold(material, streaks, 0.42, 2.6, -360, -300)
    base = lerp_node(material, base,
                     const3(material, (0.42, 0.33, 0.14), -160, -340),
                     straw_mask, 140, -420)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    emissive = binary(material, unreal.MaterialExpressionMultiply,
                      base, "", const(material, 0.08, 140, -160), "", 300, -260)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    alpha = radial_alpha(material, 1.15)
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    rough = const(material, 1.0, 140, 60)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    editor_asset_lib.save_asset(DEST + "/M_DryGrassTurf")
    unreal.log("GROUND DETAIL MATERIAL DONE " + DEST + "/M_DryGrassTurf")


def saturate(material, node, x, y):
    # Min/Max clamp instead of MaterialExpressionSaturate: every
    # material containing a Saturate node failed shader compile in
    # game (default checkerboard), materials without one compiled.
    lo = binary(material, unreal.MaterialExpressionMax,
                node, "", const(material, 0.0, x, y + 120), "", x + 140, y)
    return binary(material, unreal.MaterialExpressionMin,
                  lo, "", const(material, 1.0, x + 140, y + 120), "", x + 280, y)


def lerp_node(material, a, b, alpha, x, y):
    node = mel.create_material_expression(
        material, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, "", node, "A")
    mel.connect_material_expressions(b, "", node, "B")
    mel.connect_material_expressions(alpha, "", node, "Alpha")
    return node


def world_noise(material, freq, x, y, quality=3):
    """Noise sampled in world space: no UVs, so the huge scaled-cube
    ground slabs cannot show checkerboard texture tiling (the
    WesterTown soil/asphalt instances did exactly that in PIE
    2026-12-23). freq is cycles per cm of world XY."""
    world = mel.create_material_expression(
        material, unreal.MaterialExpressionWorldPosition, x - 320, y)
    pos = binary(material, unreal.MaterialExpressionMultiply,
                 world, "", const(material, freq, x - 320, y + 140), "", x - 160, y)
    noise = mel.create_material_expression(
        material, unreal.MaterialExpressionNoise, x, y)
    noise.set_editor_property("scale", 1.0)
    noise.set_editor_property("quality", quality)
    try:
        noise.set_editor_property("output_min", 0.0)
        noise.set_editor_property("output_max", 1.0)
    except Exception:
        pass
    mel.connect_material_expressions(pos, "", noise, "Position")
    return noise


def threshold(material, node, edge, sharpness, x, y):
    shifted = binary(material, unreal.MaterialExpressionSubtract,
                     node, "", const(material, edge, x, y + 120), "", x + 140, y)
    scaled = binary(material, unreal.MaterialExpressionMultiply,
                    shifted, "", const(material, sharpness, x + 140, y + 120), "", x + 280, y)
    return saturate(material, scaled, x + 420, y)


def finish_ground(material, name, base, emissive_strength, roughness):
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    emissive = binary(material, unreal.MaterialExpressionMultiply,
                      base, "", const(material, emissive_strength, 500, 260), "", 660, 160)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = const(material, roughness, 500, 420)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    editor_asset_lib.save_asset(DEST + "/" + name)
    unreal.log("GROUND DETAIL MATERIAL DONE " + DEST + "/" + name)


def make_ground_soil():
    """Desert soil with dry-grass colour patches baked in world
    space: large tan/dark patchiness, olive-straw grass tint where
    mid noise peaks, fine grain on top. No tiling, no checker."""
    material = fresh_material("M_GroundSoilWorld")
    large = world_noise(material, 0.0011, -700, -420)
    mid = world_noise(material, 0.007, -700, -140)
    fine = world_noise(material, 0.018, -700, 140, quality=2)
    base = lerp_node(material,
                     const3(material, (0.042, 0.033, 0.021), -460, -520),
                     const3(material, (0.125, 0.098, 0.06), -460, -400),
                     large, -240, -460)
    grass_mask = threshold(material, mid, 0.50, 3.4, -460, -140)
    grass_mask = binary(material, unreal.MaterialExpressionMultiply,
                        grass_mask, "", const(material, 0.8, -40, 40), "", 60, -140)
    base = lerp_node(material, base,
                     const3(material, (0.15, 0.17, 0.055), -240, -260),
                     grass_mask, 220, -320)
    grain = binary(material, unreal.MaterialExpressionMultiply,
                   fine, "", const(material, 0.16, -240, 300), "", -60, 140)
    grain = binary(material, unreal.MaterialExpressionAdd,
                   grain, "", const(material, 0.92, -60, 300), "", 100, 140)
    base = binary(material, unreal.MaterialExpressionMultiply,
                  base, "", grain, "", 360, -160)
    finish_ground(material, "M_GroundSoilWorld", base, 0.02, 0.97)


def make_ground_street():
    """Worn dirt/asphalt street: dark grey-brown, crack-darkened
    patches, fine aggregate grain. World space, no tiling."""
    material = fresh_material("M_GroundStreetWorld")
    large = world_noise(material, 0.0014, -700, -420)
    mid = world_noise(material, 0.009, -700, -140)
    fine = world_noise(material, 0.025, -700, 140, quality=2)
    base = lerp_node(material,
                     const3(material, (0.075, 0.07, 0.065), -460, -520),
                     const3(material, (0.23, 0.21, 0.18), -460, -400),
                     large, -240, -460)
    crack = threshold(material, mid, 0.58, 4.0, -460, -140)
    crack = binary(material, unreal.MaterialExpressionMultiply,
                   crack, "", const(material, 0.65, -40, 40), "", 60, -140)
    base = lerp_node(material, base,
                     const3(material, (0.045, 0.04, 0.035), -240, -260),
                     crack, 220, -320)
    grain = binary(material, unreal.MaterialExpressionMultiply,
                   fine, "", const(material, 0.20, -240, 300), "", -60, 140)
    grain = binary(material, unreal.MaterialExpressionAdd,
                   grain, "", const(material, 0.90, -60, 300), "", 100, 140)
    base = binary(material, unreal.MaterialExpressionMultiply,
                  base, "", grain, "", 360, -160)
    finish_ground(material, "M_GroundStreetWorld", base, 0.04, 0.92)


def make_ground_path():
    """Lighter trodden dirt for alley/backyard paths."""
    material = fresh_material("M_GroundPathWorld")
    large = world_noise(material, 0.0016, -700, -420)
    mid = world_noise(material, 0.008, -700, -140)
    fine = world_noise(material, 0.02, -700, 140, quality=2)
    base = lerp_node(material,
                     const3(material, (0.10, 0.078, 0.05), -460, -520),
                     const3(material, (0.19, 0.15, 0.09), -460, -400),
                     large, -240, -460)
    grass_mask = threshold(material, mid, 0.56, 3.2, -460, -140)
    grass_mask = binary(material, unreal.MaterialExpressionMultiply,
                        grass_mask, "", const(material, 0.55, -40, 40), "", 60, -140)
    base = lerp_node(material, base,
                     const3(material, (0.26, 0.27, 0.10), -240, -260),
                     grass_mask, 220, -320)
    grain = binary(material, unreal.MaterialExpressionMultiply,
                   fine, "", const(material, 0.16, -240, 300), "", -60, 140)
    grain = binary(material, unreal.MaterialExpressionAdd,
                   grain, "", const(material, 0.92, -60, 300), "", 100, 140)
    base = binary(material, unreal.MaterialExpressionMultiply,
                  base, "", grain, "", 360, -160)
    finish_ground(material, "M_GroundPathWorld", base, 0.02, 0.97)


def make_ground_wood():
    """Boardwalk planks: anisotropic world-space grain along X so
    each plank reads as timber instead of flat colour."""
    material = fresh_material("M_GroundWoodWorld")
    world = mel.create_material_expression(
        material, unreal.MaterialExpressionWorldPosition, -1020, -300)
    pos = binary(material, unreal.MaterialExpressionMultiply,
                 world, "",
                 const3(material, (0.0016, 0.055, 0.055), -1020, -120), "", -860, -300)
    noise = mel.create_material_expression(
        material, unreal.MaterialExpressionNoise, -700, -300)
    noise.set_editor_property("scale", 1.0)
    noise.set_editor_property("quality", 3)
    try:
        noise.set_editor_property("output_min", 0.0)
        noise.set_editor_property("output_max", 1.0)
    except Exception:
        pass
    mel.connect_material_expressions(pos, "", noise, "Position")
    fine = world_noise(material, 0.02, -700, 60, quality=2)
    base = lerp_node(material,
                     const3(material, (0.13, 0.09, 0.05), -460, -420),
                     const3(material, (0.30, 0.22, 0.12), -460, -300),
                     noise, -240, -360)
    grain = binary(material, unreal.MaterialExpressionMultiply,
                   fine, "", const(material, 0.3, -240, 220), "", -60, 60)
    grain = binary(material, unreal.MaterialExpressionAdd,
                   grain, "", const(material, 0.85, -60, 220), "", 100, 60)
    base = binary(material, unreal.MaterialExpressionMultiply,
                  base, "", grain, "", 300, -200)
    finish_ground(material, "M_GroundWoodWorld", base, 0.04, 0.95)


# Dark damp stain: true decal for hero spots, surface variant for ISM
# scatter (one draw call for hundreds of stains/ruts/footprints).
make_stain("M_GroundStainDecal", True, (0.045, 0.035, 0.025), 0.85, 0.95)
make_stain("M_GroundStain", False, (0.045, 0.035, 0.025), 0.8, 0.95)
# Pale dust/sand drift for contrast against dark soil.
make_stain("M_GroundDust", False, (0.13, 0.105, 0.065), 0.40, 1.0)
make_puddle()
make_turf()
make_ground_soil()
make_ground_street()
make_ground_path()
make_ground_wood()
unreal.log("GROUND DETAIL IMPORT ALL DONE")
