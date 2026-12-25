"""Batch 3 probe 2: AnimDataModel/Controller Python API surface and
root/pelvis track ranges for measuring clip travel speed + deciding
in-place conversion. Read-only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
OUT_DIR = PROTO + "/RetargetedSurvivor"

for cls_name in ("AnimDataModel", "AnimDataController",
                 "AnimationDataModel", "AnimationDataController"):
    cls = getattr(unreal, cls_name, None)
    if cls:
        print("PROBE2_CLASS", cls_name,
              [n for n in dir(cls) if not n.startswith("_")])

anim = unreal.load_asset(OUT_DIR + "/SV_M_Neutral_Walk_Loop_F")
dm = None
for getter in (lambda: anim.data_model,
               lambda: anim.get_editor_property("data_model"),
               lambda: anim.data_model_interface):
    try:
        dm = getter()
    except Exception as e:
        print("PROBE2_DM_GET_ERR", e)
    if dm:
        break
print("PROBE2_DATA_MODEL", dm, type(dm))
if dm:
    print("PROBE2_DM_API", [n for n in dir(dm) if not n.startswith("_")])
    for meth in ("get_bone_track_names", "get_number_of_frames",
                 "get_frame_rate", "get_play_length"):
        fn = getattr(dm, meth, None)
        if fn:
            try:
                print("PROBE2_DM", meth, fn())
            except Exception as e:
                print("PROBE2_DM", meth, "ERR", e)

# Root + pelvis track key ranges per clip (travel measurement).
registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(OUT_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
for a in sorted(assets, key=lambda x: str(x.asset_name)):
    clip = unreal.load_asset(str(a.package_name))
    if not clip:
        continue
    model = clip.data_model
    length = clip.get_play_length()
    info = []
    for bone in ("Root", "root", "pelvis"):
        track = None
        for meth in ("get_bone_track_by_name", "find_bone_track_by_name"):
            fn = getattr(model, meth, None)
            if fn:
                try:
                    track = fn(bone)
                except Exception:
                    track = None
                if track:
                    break
        if not track:
            continue
        print("PROBE2_TRACK_API", bone,
              [n for n in dir(track) if not n.startswith("_")])
        keys = None
        for prop in ("internal_track_data", "pos_keys",
                     "positional_keys"):
            try:
                keys = track.get_editor_property(prop)
                print("PROBE2_TRACK_PROP", bone, prop, type(keys),
                      str(keys)[:300])
                break
            except Exception:
                pass
        break
    print("PROBE2_CLIP", str(a.asset_name), "len=%.3f" % length)
print("PROBE2_DONE")
