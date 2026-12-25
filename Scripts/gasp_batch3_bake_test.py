"""Batch 3 bake test: duplicate one retargeted clip, bake the Aim
clip upper-body pose (spine_02 up) into it as constant track keys,
disable root motion (force root lock already on), save, reload and
verify hand pose + root lock. Agent clone local only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
SRC = PROTO + "/RetargetedSurvivor/SV_M_Neutral_Walk_Loop_F"
DST_DIR = PROTO + "/RetargetedSurvivorAim"
DST = DST_DIR + "/SVA_M_Neutral_Walk_Loop_F"
BASE = "/Game/Art/Characters/survivor_suited/survivor_suited/SkeletalMeshes/"

print("BAKETEST_SPACES", [n for n in dir(unreal.AnimPoseSpaces)
                          if not n.startswith("_")])
aim = unreal.load_asset(BASE + "survivor_suitedAim")
opts = unreal.AnimPoseEvaluationOptions()
aim_pose = aim.get_anim_pose_at_time(0.6, opts)
print("BAKETEST_AIM_BONES", aim_pose.get_bone_names())

UPPER = ["spine_02", "spine_03", "clavicle_l", "upperarm_l",
         "lowerarm_l", "hand_l", "clavicle_r", "upperarm_r",
         "lowerarm_r", "hand_r", "neck_01", "head"]
for side in ("l", "r"):
    for finger in ("thumb", "index", "middle", "ring", "pinky"):
        for i in (1, 2, 3):
            UPPER.append("%s_0%d_%s" % (finger, i, side))

aim_local = {}
for bone in UPPER:
    t = aim_pose.get_bone_pose(bone, unreal.AnimPoseSpaces.LOCAL)
    aim_local[bone] = t
    print("BAKETEST_AIM_LOCAL", bone, t.translation, t.rotation)

if unreal.EditorAssetLibrary.does_asset_exist(DST):
    unreal.EditorAssetLibrary.delete_asset(DST)
dup = unreal.EditorAssetLibrary.duplicate_asset(SRC, DST)
print("BAKETEST_DUP", dup)
clip = unreal.load_asset(DST)
dm = clip.data_model_interface
frames = dm.get_number_of_frames()
print("BAKETEST_FRAMES", frames, "len", clip.get_play_length())
ctrl = clip.controller
print("BAKETEST_CTRL", ctrl)
ctrl.open_bracket("Nightmare aim upper-body bake")
for bone in UPPER:
    t = aim_local[bone]
    ok = ctrl.set_bone_track_keys(
        bone, [t.translation] * frames, [t.rotation] * frames,
        [t.scale3d] * frames, False)
    print("BAKETEST_SET", bone, ok)
ctrl.close_bracket()
clip.set_editor_property("enable_root_motion", False)
print("BAKETEST_SAVE", unreal.EditorAssetLibrary.save_asset(
    DST, only_if_is_dirty=False))

# Reload fresh and verify pose at t=1.0: hand_r local/world, root.
clip2 = unreal.load_asset(DST)
print("BAKETEST_RELOAD_RM",
      clip2.get_editor_property("enable_root_motion"),
      clip2.get_editor_property("force_root_lock"),
      clip2.get_editor_property("root_motion_root_lock"))
pose = clip2.get_anim_pose_at_time(1.0, unreal.AnimPoseEvaluationOptions())
for bone in ("root", "pelvis", "hand_r", "hand_l", "head", "foot_l"):
    print("BAKETEST_POSE_WORLD", bone,
          pose.get_bone_pose(bone, unreal.AnimPoseSpaces.WORLD).translation)
    print("BAKETEST_POSE_LOCAL", bone,
          pose.get_bone_pose(bone, unreal.AnimPoseSpaces.LOCAL).translation)
# Compare: unbaked source hand position.
src_clip = unreal.load_asset(SRC)
src_pose = src_clip.get_anim_pose_at_time(
    1.0, unreal.AnimPoseEvaluationOptions())
for bone in ("hand_r", "hand_l"):
    print("BAKETEST_SRC_WORLD", bone,
          src_pose.get_bone_pose(bone,
                                 unreal.AnimPoseSpaces.WORLD).translation)
print("BAKETEST_DONE")
