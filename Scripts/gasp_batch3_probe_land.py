"""Batch 3: sample land/fall clip bone heights over time to find the
touchdown segment for landing-tail scrubbing. Read-only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
for name in ("SV_M_Neutral_Jump_F_Land_Stand_Light_Lfoot",
             "SV_M_Neutral_Jump_Loop_Fall",
             "SV_M_Neutral_Crouch_Idle_Loop"):
    clip = unreal.load_asset(PROTO + "/RetargetedSurvivor/" + name)
    length = clip.get_play_length()
    print("LANDPROBE_CLIP", name, "len=%.3f" % length)
    steps = 28
    for i in range(steps + 1):
        t = length * i / steps
        pose = clip.get_anim_pose_at_time(
            t, unreal.AnimPoseEvaluationOptions())
        vals = {}
        for bone in ("root", "pelvis", "foot_l", "foot_r", "head"):
            vals[bone] = pose.get_bone_pose(
                bone, unreal.AnimPoseSpaces.WORLD).translation
        print("LANDPROBE t=%.2f root=(%.0f,%.0f,%.0f) pelvis_z=%.0f "
              "foot_l_z=%.0f foot_r_z=%.0f head_z=%.0f"
              % (t, vals["root"].x, vals["root"].y, vals["root"].z,
                 vals["pelvis"].z, vals["foot_l"].z, vals["foot_r"].z,
                 vals["head"].z))
print("LANDPROBE_DONE")
