"""Batch 3 probe 3: bone track key structure + controller access +
root travel per clip. Read-only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
OUT_DIR = PROTO + "/RetargetedSurvivor"

anim = unreal.load_asset(OUT_DIR + "/SV_M_Neutral_Walk_Loop_F")
print("PROBE3_ANIM_PROPS",
      [n for n in dir(anim) if "control" in n.lower()
       or "model" in n.lower()])
for getter_name, getter in (
        ("controller_attr", lambda: anim.controller),
        ("controller_prop", lambda: anim.get_editor_property("controller")),
        ("data_model_controller",
         lambda: anim.get_editor_property("data_model_controller"))):
    try:
        print("PROBE3_CTRL", getter_name, getter())
    except Exception as e:
        print("PROBE3_CTRL", getter_name, "ERR", str(e)[:120])

print("PROBE3_DM_DIRECT", anim.data_model)
print("PROBE3_DM_IFACE", anim.data_model_interface)
_ctrl = anim.controller
print("PROBE3_DM_AFTER_CTRL", anim.data_model)
dm = anim.data_model or anim.data_model_interface
if dm is None:
    try:
        dm = _ctrl.get_model_interface()
    except Exception as e:
        print("PROBE3_DM_CTRL_ERR", e)
print("PROBE3_DM", dm)
track = dm.get_bone_track_by_name("root")
print("PROBE3_TRACK", type(track), track)
print("PROBE3_TRACK_DIR", [n for n in dir(track) if not n.startswith("_")])
for prop in ("name", "internal_track_data", "pos_keys", "rot_keys",
             "scale_keys", "positional_keys", "rotational_keys",
             "scaling_keys"):
    try:
        val = track.get_editor_property(prop)
        print("PROBE3_TRACK_PROP", prop, type(val), str(val)[:400])
    except Exception as e:
        print("PROBE3_TRACK_PROP", prop, "ERR", str(e)[:100])
try:
    print("PROBE3_SET_KEYS_DOC",
          unreal.AnimationDataController.set_bone_track_keys.__doc__)
except Exception as e:
    print("PROBE3_SET_KEYS_DOC ERR", e)

# Root travel for every clip via track pos keys if accessible.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(OUT_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
for a in sorted(assets, key=lambda x: str(x.asset_name)):
    clip = unreal.load_asset(str(a.package_name))
    model = clip.data_model or clip.data_model_interface
    length = clip.get_play_length()
    out = []
    for bone in ("root", "pelvis"):
        tr = model.get_bone_track_by_name(bone)
        keys = None
        try:
            data = tr.get_editor_property("internal_track_data")
            keys = data.get_editor_property("pos_keys")
        except Exception:
            try:
                keys = tr.get_editor_property("pos_keys")
            except Exception:
                keys = None
        if keys:
            first, last = keys[0], keys[-1]
            dx, dy, dz = last.x - first.x, last.y - first.y, last.z - first.z
            dist = (dx * dx + dy * dy) ** 0.5
            out.append("%s keys=%d d=(%.1f,%.1f,%.1f) dist2d=%.1f speed=%.1f"
                       % (bone, len(keys), dx, dy, dz, dist,
                          dist / max(length, 0.01)))
        else:
            out.append(bone + " NO_KEYS")
    print("PROBE3_TRAVEL", str(a.asset_name),
          "len=%.3f" % length, " | ".join(out))
print("PROBE3_DONE")
