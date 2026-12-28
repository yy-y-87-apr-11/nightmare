import unreal
mel = unreal.MaterialEditingLibrary
path = "/Game/Art/Materials"
name = "M_EnemyDebuffGlow"
full = f"{path}/{name}"
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.log_warning(f"GLOWMAT delete={unreal.EditorAssetLibrary.delete_asset(full)}")
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    name, path, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("used_with_skeletal_mesh", True)
color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 0)
color.set_editor_property("parameter_name", "GlowColor")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.08, 0.06, 1.0))
intensity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 220)
intensity.set_editor_property("parameter_name", "GlowIntensity")
intensity.set_editor_property("default_value", 1.6)
# Emissive = GlowColor * GlowIntensity (whole-body blood overlay;
# fresnel version did not render in capture, keep graph minimal).
mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 60)
unreal.log_warning(f"GLOWMAT connect color={mel.connect_material_expressions(color, '', mul, 'A')}")
unreal.log_warning(f"GLOWMAT connect intensity={mel.connect_material_expressions(intensity, '', mul, 'B')}")
unreal.log_warning(f"GLOWMAT connect emissive={mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)}")
# Opacity = clamp(GlowIntensity, 0, 0.55)
clamp = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, -300, 300)
clamp.set_editor_property("min_default", 0.0)
clamp.set_editor_property("max_default", 0.55)
unreal.log_warning(f"GLOWMAT connect clamp={mel.connect_material_expressions(intensity, '', clamp, '')}")
unreal.log_warning(f"GLOWMAT connect opacity={mel.connect_material_property(clamp, '', unreal.MaterialProperty.MP_OPACITY)}")
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(full)
unreal.log_warning(f"GLOWMAT created {full}")
