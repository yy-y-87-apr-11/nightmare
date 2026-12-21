import unreal
meshes=[
"/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box",
"/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_lid",
"/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_handle",
"/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_latch",
"/Game/Art/Props/can_rusted/can_rusted_1k/StaticMeshes/can_rusted_1k",
"/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tin",
"/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_pipe",
"/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tape",
]
for p in meshes:
    m=unreal.load_asset(p)
    if not m:
        unreal.log_warning(f"NANITE_OFF missing {p}"); continue
    try:
        settings=m.get_editor_property("nanite_settings")
        settings.set_editor_property("enabled", False)
        m.set_editor_property("nanite_settings", settings)
        unreal.log_warning(f"NANITE_OFF ok {p}")
    except Exception as e:
        unreal.log_warning(f"NANITE_OFF fail {p} {e}")
    unreal.EditorAssetLibrary.save_asset(p)
unreal.log_warning("NANITE_OFF_DONE")
