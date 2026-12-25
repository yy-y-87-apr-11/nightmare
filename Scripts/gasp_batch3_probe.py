"""Batch 3 probe: measure retargeted GASP clip root motion / lengths,
root-lock properties, and Python animation-data editing API surface.
Read-only: loads assets, modifies nothing."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
OUT_DIR = PROTO + "/RetargetedSurvivor"

registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(OUT_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
print("PROBE_COUNT", len(assets))
for a in sorted(assets, key=lambda x: str(x.package_name)):
    anim = unreal.load_asset(str(a.package_name))
    if not anim:
        print("PROBE_LOAD_FAIL", a.package_name)
        continue
    length = anim.get_play_length()
    props = {}
    for prop in ("enable_root_motion", "root_motion_root_lock",
                 "force_root_lock", "root_motion_root_lock_force",
                 "use_normalized_root_motion_scale"):
        try:
            props[prop] = str(anim.get_editor_property(prop))
        except Exception as e:
            props[prop] = "ERR"
    rm = "n/a"
    for meth, args in (("extract_root_motion_from_animation_range",
                        (0.0, length)),
                       ("extract_root_motion", (0.0, length, True))):
        fn = getattr(anim, meth, None)
        if fn:
            try:
                t = fn(*args)
                loc = t.translation
                rot = t.rotation
                rm = "%s loc=(%.1f,%.1f,%.1f) dist2d=%.1f speed=%.1f rot=(%.3f,%.3f,%.3f,%.3f)" % (
                    meth, loc.x, loc.y, loc.z,
                    (loc.x ** 2 + loc.y ** 2) ** 0.5,
                    (loc.x ** 2 + loc.y ** 2) ** 0.5 / max(length, 0.01),
                    rot.x, rot.y, rot.z, rot.w)
                break
            except Exception as e:
                rm = meth + " ERR " + str(e)
    print("PROBE_CLIP", str(a.asset_name), "len=%.3f" % length, props, rm)

# API surface for baking upper-body aim pose into clips from Python.
anim = unreal.load_asset(OUT_DIR + "/SV_M_Neutral_Walk_Loop_F")
if anim:
    names = [n for n in dir(anim) if not n.startswith("_")]
    for kw in ("root", "track", "data", "bone", "key", "curve", "pose"):
        print("PROBE_API", kw, [n for n in names if kw in n.lower()])
print("PROBE_UNREAL_CLASSES",
      [n for n in dir(unreal)
       if ("AnimData" in n or "AnimationData" in n or "AnimSequence" in n)
       and not n.startswith("_")])

# Survivor skeleton bone names + aim clip info (bake source).
BASE = "/Game/Art/Characters/survivor_suited/survivor_suited/SkeletalMeshes/"
mesh = unreal.load_asset(BASE + "Human")
skel = mesh.get_editor_property("skeleton") if mesh else None
print("PROBE_SKEL", skel)
if skel:
    print("PROBE_SKEL_API",
          [n for n in dir(skel) if "bone" in n.lower()])
    for meth in ("get_bone_tree", "get_reference_pose"):
        fn = getattr(skel, meth, None)
        if fn:
            try:
                print("PROBE_SKEL", meth, fn())
            except Exception as e:
                print("PROBE_SKEL", meth, "ERR", e)
for clip_name in ("survivor_suitedAim", "survivor_suitedAimWalk",
                  "survivor_suitedIdle", "survivor_suitedWalk"):
    clip = unreal.load_asset(BASE + clip_name)
    print("PROBE_LEGACY", clip_name, bool(clip),
          ("len=%.3f" % clip.get_play_length()) if clip else "")
print("PROBE_DONE")
