import unreal

# Nightmare MetaHuman survivor prototype.
# Source: Epic MetaHuman Creator preset duplicated into the project, then
# assembled with the optimized medium pipeline. This is a prototype asset,
# not yet wired into gameplay.

PRESET_PATH = "/MetaHumanCharacter/Optional/Presets/Walter.Walter"
CHARACTER_PATH = "/Game/Art/Characters/MetaHuman/SurvivorPrototype.SurvivorPrototype"
BUILD_PATH = "/Game/Art/Characters/MetaHuman/Built"
COMMON_PATH = "/Game/Art/Characters/MetaHuman/Common"

asset_lib = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(["/MetaHumanCharacter/Optional/Presets"], True)
preset = unreal.load_asset(PRESET_PATH)
if not preset:
    raise RuntimeError(f"MetaHuman preset not loadable: {PRESET_PATH}")
if asset_lib.does_asset_exist(CHARACTER_PATH):
    character = unreal.load_asset(CHARACTER_PATH)
else:
    character = asset_lib.duplicate_asset(PRESET_PATH, CHARACTER_PATH)

if not character:
    raise RuntimeError(f"Failed to create/load MetaHuman character: {CHARACTER_PATH}")

subsystem = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
if not subsystem.try_add_object_to_edit(character):
    raise RuntimeError("Unable to edit MetaHuman character; it may already be open.")

try:
    rig_request = unreal.MetaHumanCharacterAutoRiggingRequestParams()
    rig_request.blocking = True
    rig_request.report_progress = False
    rig_request.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
    subsystem.request_auto_rigging(character, rig_request)

    texture_request = unreal.MetaHumanCharacterTextureRequestParams()
    texture_request.blocking = True
    texture_request.report_progress = False
    subsystem.request_texture_sources(character, texture_request)

    build_params = unreal.MetaHumanCharacterEditorBuildParameters()
    build_params.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
    build_params.pipeline_quality = unreal.MetaHumanQualityLevel.MEDIUM
    build_params.absolute_build_path = BUILD_PATH
    build_params.common_folder_path = COMMON_PATH
    build_params.enable_wardrobe_item_validation = False
    subsystem.build_meta_human(character=character, params=build_params)
finally:
    if subsystem.is_object_added_for_editing(character):
        subsystem.remove_object_to_edit(character)

asset_lib.save_asset(CHARACTER_PATH, only_if_is_dirty=False)
unreal.log(f"NIGHTMARE_METAHUMAN_PROTOTYPE_OK {CHARACTER_PATH} -> {BUILD_PATH}")
