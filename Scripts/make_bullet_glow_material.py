import unreal

# M_BulletGlow: unlit additive tracer material (2026-12-31 bullet-glow).
# Low preset has r.BloomQuality=0, so the glow must live in the body
# itself: emissive = GlowColor * GlowIntensity, opacity = GlowOpacity.
# One material, two MIDs in ANightmareProjectileActor: bright core
# (opacity 1) + faint halo (opacity ~0.16). No per-bullet point light.
mel = unreal.MaterialEditingLibrary
path = "/Game/Art/Materials"
name = "M_BulletGlow"
full = f"{path}/{name}"
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.log_warning(f"BULLETGLOW delete={unreal.EditorAssetLibrary.delete_asset(full)}")
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    name, path, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 0)
color.set_editor_property("parameter_name", "GlowColor")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.62, 0.18, 1.0))
intensity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 220)
intensity.set_editor_property("parameter_name", "GlowIntensity")
intensity.set_editor_property("default_value", 3.0)
opacity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 400)
opacity.set_editor_property("parameter_name", "GlowOpacity")
opacity.set_editor_property("default_value", 1.0)
mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 60)
unreal.log_warning(f"BULLETGLOW connect color={mel.connect_material_expressions(color, '', mul, 'A')}")
unreal.log_warning(f"BULLETGLOW connect intensity={mel.connect_material_expressions(intensity, '', mul, 'B')}")
unreal.log_warning(f"BULLETGLOW connect emissive={mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)}")
unreal.log_warning(f"BULLETGLOW connect opacity={mel.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)}")
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(full)
unreal.log_warning(f"BULLETGLOW created {full}")
