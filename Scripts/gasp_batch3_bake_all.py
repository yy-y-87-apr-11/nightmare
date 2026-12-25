"""Batch 3 bake all: duplicate every retargeted GASP clip into
RetargetedSurvivorAim/SVA_*, bake Aim upper-body pose (spine_02 up,
constant keys sampled from survivor_suitedAim at t=0.6) over the
GASP lower body/pelvis, disable root motion (force root lock stays
on: in-place playback for CMC), save + verify each. Raw SV_ clips
untouched. Agent clone local only, gitignored."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
SRC_DIR = PROTO + "/RetargetedSurvivor"
DST_DIR = PROTO + "/RetargetedSurvivorAim"
BASE = "/Game/Art/Characters/survivor_suited/survivor_suited/SkeletalMeshes/"

UPPER = ["spine_02", "spine_03", "clavicle_l", "upperarm_l",
         "lowerarm_l", "hand_l", "clavicle_r", "upperarm_r",
         "lowerarm_r", "hand_r", "neck_01", "head"]
for side in ("l", "r"):
    for finger in ("thumb", "index", "middle", "ring", "pinky"):
        for i in (1, 2, 3):
            UPPER.append("%s_0%d_%s" % (finger, i, side))

aim = unreal.load_asset(BASE + "survivor_suitedAim")
aim_pose = aim.get_anim_pose_at_time(0.6, unreal.AnimPoseEvaluationOptions())
aim_local = {bone: aim_pose.get_bone_pose(bone, unreal.AnimPoseSpaces.LOCAL)
             for bone in UPPER}

registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(SRC_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
print("BAKEALL_INPUT", len(assets))
done = 0
for a in sorted(assets, key=lambda x: str(x.asset_name)):
    src = str(a.package_name)
    dst = DST_DIR + "/SVA_" + str(a.asset_name)[3:]
    if unreal.EditorAssetLibrary.does_asset_exist(dst):
        unreal.EditorAssetLibrary.delete_asset(dst)
    dup = unreal.EditorAssetLibrary.duplicate_asset(src, dst)
    if not dup:
        print("BAKEALL_DUP_FAIL", src)
        continue
    clip = unreal.load_asset(dst)
    frames = clip.data_model_interface.get_number_of_frames()
    ctrl = clip.controller
    # Root height: root-motion clips carry pelvis height in the
    # root bone (z~90 run/walk, 37 crouch, 79 fall); locking root
    # to the survivor ref pose (origin) sinks the body ~90cm.
    # Bake the root track constant at a reference frame instead
    # (land: touchdown frame, its first frame is 618cm up) and
    # turn force-root-lock off so the baked track is what plays.
    ref_time = 0.59 if "Land" in str(a.asset_name) else 0.0
    src_pose = clip.get_anim_pose_at_time(
        ref_time, unreal.AnimPoseEvaluationOptions())
    root_local = src_pose.get_bone_pose(
        "root", unreal.AnimPoseSpaces.LOCAL)
    ctrl.open_bracket("Nightmare aim upper-body bake")
    ok_all = bool(ctrl.set_bone_track_keys(
        "root", [root_local.translation] * frames,
        [root_local.rotation] * frames,
        [root_local.scale3d] * frames, False))
    print("BAKEALL_ROOT", str(a.asset_name), "ref_t", ref_time,
          root_local.translation)
    for bone in UPPER:
        t = aim_local[bone]
        ok = ctrl.set_bone_track_keys(
            bone, [t.translation] * frames, [t.rotation] * frames,
            [t.scale3d] * frames, False)
        ok_all = ok_all and bool(ok)
    ctrl.close_bracket()
    clip.set_editor_property("enable_root_motion", False)
    clip.set_editor_property("force_root_lock", False)
    saved = unreal.EditorAssetLibrary.save_asset(
        dst, only_if_is_dirty=False)
    verify = unreal.load_asset(dst)
    pose = verify.get_anim_pose_at_time(
        min(1.0, verify.get_play_length() * 0.5),
        unreal.AnimPoseEvaluationOptions())
    hand_r = pose.get_bone_pose("hand_r", unreal.AnimPoseSpaces.WORLD)
    pelvis = pose.get_bone_pose("pelvis", unreal.AnimPoseSpaces.WORLD)
    print("BAKEALL_CLIP", str(a.asset_name), "frames", frames,
          "set_ok", ok_all, "saved", saved,
          "rm", verify.get_editor_property("enable_root_motion"),
          "lock", verify.get_editor_property("force_root_lock"),
          "hand_r_z=%.1f pelvis_z=%.1f" % (hand_r.translation.z,
                                           pelvis.translation.z))
    done += 1
print("BAKEALL_DONE", done)
