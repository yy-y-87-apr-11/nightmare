# Migrate a curated subset of the user's Fab WesternDesertTown pack
# into the Nightmare agent clone. Fab assets stay local-only
# (.gitignore: Content/WesterTown/); never commit them to the
# public repo. Run inside the WesternDesertTown project:
#   UnrealEditor-Cmd WesternDesertTown.uproject -run=pythonscript \
#     -script=Scripts/migrate_western_town.py
# Dependencies (materials/textures/parent BP) migrate automatically.
#
# Scene contract (NightmareSceneLayout / NightmareArtSubsystem):
# exactly two enterable buildings -- the large Hotel (the pack's
# biggest building; GeneralStore as its fallback) and the small
# CommonHouse (Storage as its fallback) -- plus lanterns, dense
# nature scatter and western dressing props. The windmill, modern
# lighting poles and the water tower are deliberately NOT migrated:
# they are not spawned, and every extra package costs load time.
import unreal

DEST = r"D:\DDD\agent\nightmare\Content"

PACKAGES = [
    # The two enterable buildings (modular BPs) + lanterns
    "/Game/WesterTown/Blueprints/Buildings/BP_B_Hotel",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_GeneralStore",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_CommonHouse1",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_Storage",
    "/Game/WesterTown/Blueprints/Props/BP_Lantern",
    "/Game/WesterTown/Blueprints/Props/BP_WallLantern",
    # Desert nature: dense cactus / scrub / rocks inside and outside
    # the fence line
    "/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_1",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_2",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_3",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Barrel_Cactus_1",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Opuntia1",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_1",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_2",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1",
    "/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Hay_Ball",
    "/Game/WesterTown/Models/Nature/Rocks/SM_Medium_Rock_1",
    "/Game/WesterTown/Models/Nature/Rocks/SM_Rock_Boulder_1",
    # Western dressing: well, barrels, crates, sacks, milk cans
    "/Game/WesterTown/Models/Structure/Outside/SM_Well",
    "/Game/WesterTown/Models/Props/SM_Supply_Box_Set1",
    "/Game/WesterTown/Models/Props/SM_Barrel_Tall_Set1",
    "/Game/WesterTown/Models/Props/SM_Fabric_Sack_Set1",
    "/Game/WesterTown/Models/Props/SM_Milk_Container_Set1",
    "/Game/WesterTown/Models/Props/SM_Lantern",
]

missing = [p for p in PACKAGES if not unreal.EditorAssetLibrary.does_asset_exist(p)]
for p in missing:
    unreal.log_warning("MIGRATE_WESTERN missing " + p)
todo = [p for p in PACKAGES if p not in missing]
unreal.log("MIGRATE_WESTERN migrating %d packages -> %s" % (len(todo), DEST))
tools = unreal.AssetToolsHelpers.get_asset_tools()
tools.migrate_packages(todo, DEST)
unreal.log("MIGRATE_WESTERN done")
