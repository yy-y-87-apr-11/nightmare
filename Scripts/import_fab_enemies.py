"""Import Fab enemy models (agent-local FabLibrary, never public repo).

Enemy_Entity_from_Spa (basic slender) + Alien_Apparition (special
hunched), Standard License free. Each ships biped/Animation_Walking_
withSkin.fbx and Animation_Running_withSkin.fbx (mesh+skin+clip).

Run headless as nightmare-agent:
  UnrealEditor-Cmd.exe Nightmare.uproject -run=pythonscript -script="Scripts/import_fab_enemies.py"

Assets land in /Game/Art/Characters/Fab/<Name>/ (mesh named <Name>).
Prints FABPROBE lines: asset class, skeleton bones, anim lengths,
mesh bounds height so C++ scale/paths match reality.
"""
import os
import unreal

FAB = r"D:\DDD\agent\FabLibrary"
MODELS = [
    ("Enemy_Entity_from_Spa", r"Enemy_Entity_from_Spa-88166060\enemy_entity_from_spa\biped"),
    ("Alien_Apparition", r"Alien_Apparition-0cf75998\alien_apparition\biped"),
]

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_fbx(filename, dest_path, dest_name, import_mesh, skeleton=None):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.automated = True
    task.replace_existing = True
    task.save = True
    options = unreal.FbxImportUI()
    options.import_mesh = import_mesh
    options.import_animations = True
    options.import_materials = True
    options.import_textures = True
    options.import_as_skeletal = True
    if skeleton is not None:
        options.skeleton = skeleton
    task.options = options
    asset_tools.import_asset_tasks([task])
    print("FABIMPORT", dest_name, list(task.imported_object_paths))
    return list(task.imported_object_paths)


for name, sub in MODELS:
    folder = os.path.join(FAB, sub)
    dest = "/Game/Art/Characters/Fab/" + name
    dest_run = dest + "Run"
    walking = os.path.join(folder, "Animation_Walking_withSkin.fbx")
    running = os.path.join(folder, "Animation_Running_withSkin.fbx")
    print("FABSRC", name, os.path.exists(walking), os.path.exists(running))
    if unreal.EditorAssetLibrary.does_asset_exist(
            dest_run + "/" + name + "_Running_Anim") and \
            unreal.EditorAssetLibrary.does_asset_exist(
            dest + "/" + name + "_Anim"):
        print("FABSKIP", name, "clips exist")
    else:
        # Fresh import, running first: Interchange dedups the second
        # clip against the first when both FBXs share node names.
        for d in (dest, dest_run):
            if unreal.EditorAssetLibrary.does_directory_exist(d):
                unreal.EditorAssetLibrary.delete_directory(d)
        import_fbx(running, dest_run, name + "_Running", True)
        import_fbx(walking, dest, name, True)
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    skeleton = None
    for data in registry.get_assets_by_path(dest, recursive=True):
        if str(data.asset_name) == name + "_Skeleton":
            skeleton = data.get_asset()
    print("FABSKELETON", name, skeleton.get_path_name() if skeleton else None)
    run_anim = None
    if unreal.EditorAssetLibrary.does_asset_exist(
            dest_run + "/" + name + "_Running_Anim"):
        run_anim = unreal.EditorAssetLibrary.load_asset(
            dest_run + "/" + name + "_Running_Anim")
    if run_anim and skeleton:
        run_skel = unreal.EditorAssetLibrary.load_asset(
            dest_run + "/" + name + "_Running_Skeleton")
        methods = [m for m in dir(skeleton) if "compat" in m.lower()]
        print("FABCOMPAT", name, methods)
        try:
            skeleton.add_compatible_skeleton(run_skel)
            unreal.EditorAssetLibrary.save_loaded_asset(skeleton)
            print("FABREBIND", name, "compatible ok")
        except Exception as exc:
            print("FABREBIND", name, "failed", exc)

registry = unreal.AssetRegistryHelpers.get_asset_registry()
for name, _ in MODELS:
    dest = "/Game/Art/Characters/Fab/" + name
    for data in registry.get_assets_by_path(dest, recursive=True):
        cls = str(data.asset_class_path.asset_name)
        extra = ""
        asset = data.get_asset()
        if cls == "SkeletalMesh" and asset:
            bounds = asset.get_bounds()
            extra = "bounds_extent=%s origin=%s" % (bounds.box_extent, bounds.origin)
            skel = asset.skeleton
            if skel:
                bones = [str(b) for b in skel.get_bone_names()] if hasattr(skel, "get_bone_names") else []
                extra += " bones=%d %s" % (len(bones), bones[:12])
        if cls == "AnimSequence" and asset:
            extra = "length=%.2f" % asset.get_play_length()
        print("FABPROBE", name, data.asset_name, cls, data.package_name, extra)
print("FAB_IMPORT_DONE")
