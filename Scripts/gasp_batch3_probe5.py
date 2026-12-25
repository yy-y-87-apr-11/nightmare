"""Batch 3 probe 5: AnimPose sampling API + root/pelvis travel via
pose samples at clip start/end. Read-only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
OUT_DIR = PROTO + "/RetargetedSurvivor"

anim = unreal.load_asset(OUT_DIR + "/SV_M_Neutral_Walk_Loop_F")
print("PROBE5_POSE_DOC", anim.get_anim_pose_at_time.__doc__)
print("PROBE5_OPTS_CLASSES",
      [n for n in dir(unreal) if "EvaluationOptions" in n])
opts = unreal.AnimPoseEvaluationOptions()
print("PROBE5_OPTS", opts)
pose = anim.get_anim_pose_at_time(0.0, opts)
print("PROBE5_POSE", type(pose))
print("PROBE5_POSE_DIR", [n for n in dir(pose) if not n.startswith("_")])
print("PROBE5_ANIMPOSE_CLASSES",
      [n for n in dir(unreal) if "AnimPose" in n or "PoseSpace" in n])


def bone_loc(clip, time, bone):
    p = clip.get_anim_pose_at_time(time, unreal.AnimPoseEvaluationOptions())
    for meth, args in (("get_bone_pose", (bone,)),
                       ("get_bone_pose", (bone, unreal.AnimPoseSpaces.WORLD)),
                       ("get_bone_transform", (bone,))):
        fn = getattr(p, meth, None)
        if not fn:
            continue
        try:
            t = fn(*args)
            return t.translation
        except Exception as e:
            print("PROBE5_BONE_ERR", meth, args, str(e)[:100])
    return None


registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(OUT_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
for a in sorted(assets, key=lambda x: str(x.asset_name)):
    clip = unreal.load_asset(str(a.package_name))
    length = clip.get_play_length()
    out = []
    for bone in ("root", "pelvis"):
        f = bone_loc(clip, 0.0, bone)
        l = bone_loc(clip, max(length - 0.001, 0.0), bone)
        if f and l:
            dx, dy, dz = l.x - f.x, l.y - f.y, l.z - f.z
            dist = (dx * dx + dy * dy) ** 0.5
            out.append("%s d=(%.1f,%.1f,%.1f) dist=%.1f speed=%.1f "
                       "start=(%.1f,%.1f,%.1f)"
                       % (bone, dx, dy, dz, dist,
                          dist / max(length, 0.01), f.x, f.y, f.z))
        else:
            out.append(bone + " NO_POSE")
    print("PROBE5_TRAVEL", str(a.asset_name),
          "len=%.3f" % length, " | ".join(out))
print("PROBE5_DONE")
