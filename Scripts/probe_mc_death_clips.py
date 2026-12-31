"""Probe MC Sample fall-to-floor candidates for the player death fall.

Read-only. Neither GASP nor MC Sample ships a death/die clip
(docs/art_preproduction/gasp_inventory.md, dekogon_mc_inventory.md);
the closest existing clips are InjuredBelly DropToFloor (+Loop),
Fight Knockdown/Kickdown victim (B) and Stand->ProneCrawl.
Prints length, root motion, skeleton and pelvis height trajectory
so the choice is evidence-based, not guessed.
Run in the agent clone via UnrealEditor-Cmd -ExecutePythonScript.
"""
import unreal

CANDIDATES = [
    "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor",
    "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor_Loop",
    "/Game/MC_Sample/Animations/Injured/am_InjuredBelly_DropToFloor_GetUp",
    "/Game/MC_Sample/Animations/Fight/am_Ready_Fight_01_Knockdown_A",
    "/Game/MC_Sample/Animations/Fight/af_Ready_Fight_01_Knockdown_B",
    "/Game/MC_Sample/Animations/Fight/am_Ready_Fight_02_Kickdown_A",
    "/Game/MC_Sample/Animations/Fight/af_Ready_Fight_02_Kickdown_B",
    "/Game/MC_Sample/Animations/ProneCrawl/am_Stand_Trans_ProneCrawl",
    "/Game/MC_Sample/Animations/ProneCrawl/am_ProneCrawl_Trans_Stand",
]


def bone_loc(clip, time, bone):
    pose = clip.get_anim_pose_at_time(time, unreal.AnimPoseEvaluationOptions())
    try:
        return pose.get_bone_pose(bone, unreal.AnimPoseSpaces.WORLD).translation
    except Exception as e:
        print("MCDEATH_BONE_ERR", bone, str(e)[:120])
        return None


for path in CANDIDATES:
    clip = unreal.load_asset(path)
    if not clip:
        print("MCDEATH_MISSING", path)
        continue
    length = clip.get_play_length()
    skel = clip.get_editor_property("skeleton")
    samples = []
    for frac in (0.0, 0.25, 0.5, 0.75, 1.0):
        t = min(frac * length, max(length - 0.001, 0.0))
        pelvis = bone_loc(clip, t, "pelvis")
        head = bone_loc(clip, t, "head")
        samples.append(
            "t=%.2f pelvis=%s head=%s" % (
                t,
                "(%.0f,%.0f,%.0f)" % (pelvis.x, pelvis.y, pelvis.z) if pelvis else "?",
                "(%.0f,%.0f,%.0f)" % (head.x, head.y, head.z) if head else "?"))
    print("MCDEATH_CLIP", path.rsplit("/", 1)[-1],
          "len=%.3f" % length,
          "rootmotion=%s" % clip.get_editor_property("enable_root_motion"),
          "skel=%s" % (skel.get_path_name() if skel else None))
    for line in samples:
        print("MCDEATH_POSE", path.rsplit("/", 1)[-1], line)
print("MCDEATH_PROBE_DONE")
