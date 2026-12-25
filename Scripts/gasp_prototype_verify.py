import unreal

PROTO = "/Game/Art/Characters/GASPPrototype"
registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = registry.get_assets_by_path(PROTO, recursive=True)
print("VERIFY_TOTAL", len(assets))
ok = 0
for a in sorted(assets, key=lambda x: str(x.package_name)):
    obj = unreal.load_asset(str(a.package_name))
    print("VERIFY", str(a.package_name),
          str(a.asset_class_path.asset_name), bool(obj))
    ok += 1 if obj else 0
print("VERIFY_OK", ok, "/", len(assets))
print("VERIFY_DONE")
