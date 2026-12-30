import unreal

MATS = [
    "/Game/Art/Props/medical_box/medical_box_1k/Materials/medical_box",
    "/Game/Art/Props/can_rusted/can_rusted_1k/Materials/can_rusted",
    "/Game/Art/Props/lubricant_spray/lubricant_spray_1k/Materials/lubricant_spray",
    "/Game/Art/Props/modular_chainlink_fence/modular_chainlink_fence_1k/Materials/modular_chainlink_fence_wire",
    "/Game/Art/Props/cardboard_box_01/cardboard_box_01_1k/Materials/cardboard_box_01",
]
mel = unreal.MaterialEditingLibrary
for path in MATS:
    mat = unreal.load_asset(path)
    if not mat:
        unreal.log_warning(f"MATPROBE MISSING {path}")
        continue
    unreal.log_warning(f"MATPROBE {path} class={mat.get_class().get_name()}")
    try:
        for name in mel.get_texture_parameter_names(mat):
            tex = mel.get_material_instance_texture_parameter_value(mat, name) \
                if isinstance(mat, unreal.MaterialInstance) else None
            unreal.log_warning(f"MATPROBE   texparam {name} = {tex}")
    except Exception as e:
        unreal.log_warning(f"MATPROBE   texparam err {e}")
    try:
        for name in mel.get_scalar_parameter_names(mat):
            val = mel.get_material_instance_scalar_parameter_value(mat, name) \
                if isinstance(mat, unreal.MaterialInstance) else None
            unreal.log_warning(f"MATPROBE   scalar {name} = {val}")
        for name in mel.get_vector_parameter_names(mat):
            val = mel.get_material_instance_vector_parameter_value(mat, name) \
                if isinstance(mat, unreal.MaterialInstance) else None
            unreal.log_warning(f"MATPROBE   vector {name} = {val}")
    except Exception as e:
        unreal.log_warning(f"MATPROBE   scalar err {e}")
    try:
        exprs = mel.get_material_expressions(mat)
        unreal.log_warning(f"MATPROBE   expressions={len(exprs)}")
        for ex in exprs:
            extra = ""
            if isinstance(ex, unreal.MaterialExpressionTextureSample):
                extra = f" texture={ex.get_editor_property('texture')}"
            unreal.log_warning(f"MATPROBE     {ex.get_class().get_name()}{extra}")
    except Exception as e:
        unreal.log_warning(f"MATPROBE   expr err {e}")
unreal.log_warning("MATPROBE DONE")
