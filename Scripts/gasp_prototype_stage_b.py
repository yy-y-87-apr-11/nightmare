"""Stage B: inspect copied GASP test set in Nightmare, then rename
/Game/Characters/UEFN_Mannequin -> /Game/Art/Characters/GASPPrototype/SourceUEFN
(editor move fixes internal references; redirectors may remain)."""
import unreal

SRC_DIR = "/Game/Characters/UEFN_Mannequin"
DST_DIR = "/Game/Art/Characters/GASPPrototype/SourceUEFN"
CLIPS = [
    "Animations/Idle/M_Neutral_Stand_Idle_Loop",
    "Animations/Walk/M_Neutral_Walk_Loop_F",
    "Animations/Walk/M_Neutral_Walk_Loop_LL",
    "Animations/Run/M_Neutral_Run_Loop_F",
    "Animations/Run/M_Neutral_Run_Loop_LL",
    "Animations/Jump/M_Neutral_Jump_Loop_Fall",
    "Animations/Jump/M_Neutral_Jump_F_Land_Stand_Light_Lfoot",
    "Animations/Idle/M_Neutral_Crouch_Idle_Loop",
]

print("STAGEB_ENUM RetargetSourceOrTarget",
      [x for x in dir(unreal.RetargetSourceOrTarget) if not x.startswith("_")])
print("STAGEB_ENUM AutoMapChainType",
      [x for x in dir(unreal.AutoMapChainType) if not x.startswith("_")])

if unreal.EditorAssetLibrary.does_directory_exist(DST_DIR):
    raise SystemExit("STAGEB_ABORT destination exists: " + DST_DIR)

for rel in CLIPS:
    path = SRC_DIR + "/" + rel
    anim = unreal.load_asset(path)
    if not anim:
        print("STAGEB_CLIP_LOAD_FAIL", path)
        continue
    skel = None
    root_motion = None
    try:
        skel = anim.get_editor_property("skeleton")
    except Exception as e:
        skel = "ERR " + str(e)
    for prop in ("enable_root_motion", "root_motion_root_lock"):
        try:
            root_motion = (prop, anim.get_editor_property(prop))
            break
        except Exception:
            pass
    length = None
    for meth in ("get_play_length", "get_sequence_length"):
        fn = getattr(anim, meth, None)
        if fn:
            try:
                length = fn()
                break
            except Exception:
                pass
    print("STAGEB_CLIP", rel, "len=", length, "skel=", skel,
          "root_motion=", root_motion)

ik = unreal.load_asset(SRC_DIR + "/Rigs/IK_UEFN_Mannequin")
print("STAGEB_IK", ik)
if ik:
    ctrl = unreal.IKRigController.get_controller(ik)
    print("STAGEB_IK_MESH", ctrl.get_skeletal_mesh())
    print("STAGEB_IK_ROOT", ctrl.get_retarget_root())
    for chain in ctrl.get_retarget_chains():
        info = {}
        for prop in ("chain_name", "start_bone", "end_bone", "ik_goal_name"):
            try:
                info[prop] = str(chain.get_editor_property(prop))
            except Exception as e:
                info[prop] = "ERR"
        print("STAGEB_CHAIN", info)
    print("STAGEB_GOALS", [str(g) for g in ctrl.get_all_goals()])

ok = unreal.EditorAssetLibrary.rename_directory(SRC_DIR, DST_DIR)
print("STAGEB_RENAME", ok)
saved = unreal.EditorAssetLibrary.save_directory(
    "/Game/Art/Characters/GASPPrototype", only_if_is_dirty=False,
    recursive=True)
print("STAGEB_SAVE", saved)

registry = unreal.AssetRegistryHelpers.get_asset_registry()
for folder in ("/Game/Art/Characters/GASPPrototype", "/Game/Characters"):
    assets = registry.get_assets_by_path(folder, recursive=True)
    print("STAGEB_LIST", folder, len(assets))
    for a in assets:
        print("STAGEB_ASSET", str(a.package_name),
              str(a.asset_class_path.asset_name))
print("STAGEB_DONE")
