"""Cap referenced-pack textures for 6GB VRAM (PIE 2026-12-25:
video memory exhausted 230-307MB over budget).

Run headless as nightmare-agent with Editor CLOSED. Caps only:
WesterTown textures 1024, DirtGrimeFree 1024, Megascans 1024,
OldWest curated prop textures (VOL5/6 names used in backyard)
1024. Does not touch StonePineForest/sA_Megapack (unreferenced;
audit cooked refs before packaging instead).
"""
import unreal

lib = unreal.EditorAssetLibrary
RULES = [
    ("/Game/WesterTown/Textures", 1024),
    ("/Game/DirtGrimeFree/Textures", 1024),
    ("/Game/Art/Decals/Megascans/Textures", 1024),
]
OLDWEST_KEEP = ("Outhouse", "Barrels", "Crate", "Bench", "Farm_Tool",
                "Toolbox", "Saw_Blades", "Piano", "Candles",
                "Wall_Deer_Mount", "Job_Board", "Curtains", "Rug",
                "Stove", "Chest")
capped = 0
for root, cap in RULES:
    for asset_path in lib.list_assets(root, recursive=True):
        tex = lib.load_asset(asset_path)
        if not tex:
            continue
        try:
            tex.set_editor_property("max_texture_size", cap)
            capped += 1
        except Exception as exc:
            unreal.log_warning("VRAMCAP %s %s" % (asset_path, exc))
        lib.save_asset(asset_path.split(".")[0])
for asset_path in lib.list_assets("/Game/OldWest", recursive=True):
    if "/Textures/" not in asset_path or "_NN_" in asset_path:
        continue
    if not any(k in asset_path for k in OLDWEST_KEEP):
        continue
    tex = lib.load_asset(asset_path)
    if not tex:
        continue
    try:
        tex.set_editor_property("max_texture_size", 1024)
        capped += 1
    except Exception as exc:
        unreal.log_warning("VRAMCAP %s %s" % (asset_path, exc))
    lib.save_asset(asset_path.split(".")[0])
unreal.log("VRAMCAP DONE capped=%d" % capped)
