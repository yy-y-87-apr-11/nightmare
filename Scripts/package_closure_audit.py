"""Referenced-closure audit for minimal packaging.

Seeds: /Game/... string paths from Source (Scripts/package_seeds.txt,
regenerate with grep) plus dynamic-prefix directories that code builds
paths into. BFS over AssetRegistry hard+soft package dependencies.
Writes Saved/package_audit.json: per-root referenced vs total bytes and
the unreferenced OldWest file list (deletion candidates; FabLibrary
retains originals). Read-only: deletes nothing.
"""
import json
import os

import unreal

PROJECT_DIR = unreal.Paths.project_dir()
CONTENT_DIR = os.path.join(PROJECT_DIR, "Content")
SEEDS_FILE = os.path.join(PROJECT_DIR, "Scripts", "package_seeds.txt")
OUT_FILE = os.path.join(PROJECT_DIR, "Saved", "package_audit.json")

# Code builds paths dynamically into these prefixes; keep everything under.
PREFIX_KEEPS = [
    "/Game/Art/Characters/GASPPrototype/",
    "/Game/Art/Characters/survivor_suited/",
    "/Game/Art/Characters/",  # EnemyActor %s/%s/SkeletalMeshes/%s
    "/Game/Art/Weapons/bolt_action_rifle_7_62",
    "/Game/UI/Gothic/",
    "/Game/UI/",
    "/Game/Audio/",
    "/Game/Map/",
]

# MetaHuman deferred (plugin disabled in .uproject to drop 776.7MB of
# AlwaysCook plugin content from the package); its prototype asset must
# not enter the cook closure or cook fails on the missing plugin class.
EXCLUDE_PREFIXES = ["/Game/Art/Characters/MetaHuman/"]


def excluded(pkg):
    return any(pkg.startswith(x) for x in EXCLUDE_PREFIXES)


registry = unreal.AssetRegistryHelpers.get_asset_registry()
# 2027-01-01: without a synchronous scan the registry is empty in
# this commandlet, every seed reports missing, keep_list shrinks to
# prefix keeps only, and the label step aborts (or worse, would
# truncate PAL). Same guard as package_cap_and_label.py.
registry.scan_paths_synchronous(["/Game"], True)
options = unreal.AssetRegistryDependencyOptions(
    include_soft_package_references=True,
    include_hard_package_references=True,
    include_searchable_names=False,
    include_soft_management_references=False,
    include_hard_management_references=False,
)


def package_of(seed):
    return seed.split(".")[0].rstrip("/")


seeds = []
with open(SEEDS_FILE) as f:
    for line in f:
        line = line.strip()
        if line:
            seeds.append(line)

keep_packages = set()
queue = []
for seed in seeds:
    pkg = package_of(seed)
    if seed.endswith("/") or "." not in seed.rsplit("/", 1)[-1]:
        continue  # prefix seed, handled below
    if pkg not in keep_packages:
        keep_packages.add(pkg)
        queue.append(pkg)

# Prefix keeps: every asset under the prefix is a seed.
all_assets = registry.get_assets_by_path("/Game", recursive=True)
prefix_seed_count = 0
for data in all_assets:
    pkg = str(data.package_name)
    if not excluded(pkg) and any(pkg.startswith(p.rstrip("/")) for p in PREFIX_KEEPS):
        if pkg not in keep_packages:
            keep_packages.add(pkg)
            queue.append(pkg)
            prefix_seed_count += 1

missing_seeds = []
for seed in seeds:
    if seed.endswith("/"):
        continue
    pkg = package_of(seed)
    if not registry.get_assets_by_package_name(pkg):
        missing_seeds.append(seed)

while queue:
    pkg = queue.pop()
    for dep in registry.get_dependencies(pkg, options) or []:
        dep = str(dep)
        if dep.startswith("/Game/") and not excluded(dep) and dep not in keep_packages:
            keep_packages.add(dep)
            queue.append(dep)


def disk_path(pkg):
    rel = pkg[len("/Game/"):]
    for ext in (".uasset", ".umap"):
        p = os.path.join(CONTENT_DIR, rel.replace("/", os.sep) + ext)
        if os.path.exists(p):
            return p
    return None


roots = {}
oldwest_unref = []
for data in all_assets:
    pkg = str(data.package_name)
    root = pkg.split("/")[2] if pkg.count("/") >= 2 else "?"
    entry = roots.setdefault(root, {"total_bytes": 0, "ref_bytes": 0,
                                    "total": 0, "ref": 0})
    p = disk_path(pkg)
    size = os.path.getsize(p) if p else 0
    entry["total_bytes"] += size
    entry["total"] += 1
    if pkg in keep_packages:
        entry["ref_bytes"] += size
        entry["ref"] += 1
    elif root == "OldWest" and p:
        oldwest_unref.append({"package": pkg, "path": p, "bytes": size})

report = {
    "seed_count": len(seeds),
    "prefix_seed_count": prefix_seed_count,
    "keep_packages": len(keep_packages),
    "missing_seeds": missing_seeds,
    "roots": roots,
    "oldwest_unref_count": len(oldwest_unref),
    "oldwest_unref_bytes": sum(x["bytes"] for x in oldwest_unref),
    "oldwest_unref": oldwest_unref,
    "keep_list": sorted(keep_packages),
}
os.makedirs(os.path.dirname(OUT_FILE), exist_ok=True)
with open(OUT_FILE, "w") as f:
    json.dump(report, f, indent=1)

for root, e in sorted(roots.items()):
    unreal.log("PKGAUDIT root=%s ref=%d/%d refMB=%.1f totalMB=%.1f" % (
        root, e["ref"], e["total"], e["ref_bytes"] / 1e6,
        e["total_bytes"] / 1e6))
unreal.log("PKGAUDIT keep=%d missing_seeds=%d oldwest_unref=%d "
           "oldwest_unrefMB=%.1f" % (
               len(keep_packages), len(missing_seeds),
               len(oldwest_unref), report["oldwest_unref_bytes"] / 1e6))
for m in missing_seeds:
    unreal.log_warning("PKGAUDIT missing seed %s" % m)
