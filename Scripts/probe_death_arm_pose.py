"""Probe hand/arm pose of MC DropToFloor source vs retargeted survivor clip.

Prints shoulder/elbow/hand/pelvis/spine world positions at several
fractions so clutch-belly (hands in front of pelvis, low) can be told
apart from arms folded behind the back / overhead.
"""
import unreal

CLIPS = [
    ("SRC", "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor"),
    ("TGT", "/Game/Art/Characters/MCDeathRetargeted/SVM_am_InjuredBelly_DropToFloor"),
]
BONES = ["pelvis", "spine_02", "spine_03", "neck_01", "head",
         "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l",
         "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r",
         "thigh_l", "calf_l", "foot_l"]

for tag, path in CLIPS:
    clip = unreal.load_asset(path)
    print("ARMPOSE_CLIP", tag, path, bool(clip))
    if not clip:
        continue
    length = clip.get_play_length()
    for frac in (0.0, 0.15, 0.3, 0.45, 0.6, 0.8, 1.0):
        t = min(frac * length, max(length - 0.001, 0.0))
        pose = clip.get_anim_pose_at_time(
            t, unreal.AnimPoseEvaluationOptions())
        parts = []
        for bone in BONES:
            try:
                p = pose.get_bone_pose(
                    bone, unreal.AnimPoseSpaces.WORLD).translation
                parts.append("%s=(%.0f,%.0f,%.0f)" % (bone, p.x, p.y, p.z))
            except Exception as e:
                parts.append("%s=ERR" % bone)
        print("ARMPOSE", tag, "frac=%.2f" % frac, " ".join(parts))
print("ARMPOSE_DONE")
