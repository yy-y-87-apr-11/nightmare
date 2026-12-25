"""Batch 3 probe 4: bone_animation_tracks list structure + root
travel measurement for all retargeted clips. Read-only."""
import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
OUT_DIR = PROTO + "/RetargetedSurvivor"


def track_keys(track):
    data = track.get_editor_property("internal_track_data")
    for prop in ("pos_keys", "positional_keys"):
        try:
            return data.get_editor_property(prop)
        except Exception:
            pass
    return None


anim = unreal.load_asset(OUT_DIR + "/SV_M_Neutral_Walk_Loop_F")
dm = anim.data_model_interface
tracks = dm.get_bone_animation_tracks()
print("PROBE4_TRACKS", type(tracks), len(tracks))
for tr in tracks[:3]:
    print("PROBE4_TRACK", tr.get_editor_property("name"),
          tr.get_editor_property("bone_tree_index"))
    data = tr.get_editor_property("internal_track_data")
    print("PROBE4_DATA_DIR", [n for n in dir(data)
                              if not n.startswith("_")])
    for prop in ("pos_keys", "rot_keys", "scale_keys"):
        try:
            keys = data.get_editor_property(prop)
            print("PROBE4_KEYS", prop, len(keys), str(keys[0])[:120],
                  str(keys[-1])[:120])
        except Exception as e:
            print("PROBE4_KEYS", prop, "ERR", str(e)[:100])

registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = [a for a in registry.get_assets_by_path(OUT_DIR, recursive=True)
          if str(a.asset_class_path.asset_name) == "AnimSequence"]
for a in sorted(assets, key=lambda x: str(x.asset_name)):
    clip = unreal.load_asset(str(a.package_name))
    model = clip.data_model_interface
    length = clip.get_play_length()
    by_name = {}
    for tr in model.get_bone_animation_tracks():
        by_name[str(tr.get_editor_property("name"))] = tr
    out = []
    for bone in ("root", "pelvis"):
        keys = track_keys(by_name[bone]) if bone in by_name else None
        if keys:
            f, l = keys[0], keys[-1]
            dx, dy, dz = l.x - f.x, l.y - f.y, l.z - f.z
            dist = (dx * dx + dy * dy) ** 0.5
            zs = [k.z for k in keys]
            out.append("%s n=%d d=(%.1f,%.1f,%.1f) dist=%.1f speed=%.1f "
                       "zrange=(%.1f,%.1f)"
                       % (bone, len(keys), dx, dy, dz, dist,
                          dist / max(length, 0.01), min(zs), max(zs)))
        else:
            out.append(bone + " NO_KEYS")
    print("PROBE4_TRAVEL", str(a.asset_name),
          "len=%.3f" % length, " | ".join(out))
print("PROBE4_DONE")
