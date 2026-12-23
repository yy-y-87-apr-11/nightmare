"""Import ZBrush-sculpted terrain OBJ exports into /Game/Art/Terrain.

Source: Tools/ZBrush/TerrainBatchTemplate.txt run in ZBrush 2022 via
Scripts/run_zbrush_terrain.ps1 (RockCluster / RubbleSlab /
MesaSilhouette / GravelCluster / CrackedEarthSlab). Geometry is
ZBrush DynaMesh-fused + polish/inflate (batch sculpt, not hand work);
material is the local WesterTown rock instance when present, else the
CC0 concrete material. Run headless as nightmare-agent with absolute
script path and -abslog (see import_cc0_materials.py notes).
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
EXPORTS = os.path.join(PROJECT_DIR, "ThirdParty", "ZBrushTerrain", "Exports")
DEST = "/Game/Art/Terrain"
NAMES = ["RockCluster", "RubbleSlab", "MesaSilhouette",
         "GravelCluster", "CrackedEarthSlab"]

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary

rock_mat = editor_asset_lib.load_asset(
    "/Game/WesterTown/Materials/Nature/Rocks/MI_Rock_Desert")
if not rock_mat:
    rock_mat = editor_asset_lib.load_asset("/Game/Art/Materials/M_Concrete034")

imported = 0
for name in NAMES:
    path = os.path.join(EXPORTS, name + "_Low.obj")
    if not os.path.exists(path):
        unreal.log_warning("ZBRUSH_TERRAIN_IMPORT missing " + path)
        continue
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST
    task.destination_name = "SM_ZB_" + name
    task.replace_existing = True
    task.automated = True
    task.save = True
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.static_mesh_import_data.combine_meshes = True
    options.static_mesh_import_data.generate_lightmap_u_vs = True
    # ZBrush exports in ~1-unit sculpt space; UE units are cm.
    options.static_mesh_import_data.import_uniform_scale = 100.0
    task.options = options
    asset_tools.import_asset_tasks([task])
    mesh = editor_asset_lib.load_asset(DEST + "/SM_ZB_" + name)
    if mesh:
        if rock_mat:
            mesh.set_material(0, rock_mat)
        editor_asset_lib.save_asset(DEST + "/SM_ZB_" + name)
        imported += 1
        unreal.log("ZBRUSH_TERRAIN_IMPORT ok " + name)
    else:
        unreal.log_warning("ZBRUSH_TERRAIN_IMPORT failed " + name)
unreal.log("ZBRUSH_TERRAIN_IMPORT DONE imported=%d" % imported)
