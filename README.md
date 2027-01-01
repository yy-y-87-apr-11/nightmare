# Nightmare

Unreal Engine 5.8 multiplayer survival-horror prototype (Steam lobby,
observer possession, special infected, destructible western town).

## Fresh clone

Binary assets are **not** all in this repository: Fab/marketplace
content cannot be redistributed, several generated `.uasset` files are
gitignored, and some tracked binaries are Git LFS objects. A plain
`git clone` therefore does **not** produce a complete, playable
project by itself.

Follow the full regeneration procedure before opening the project for
real work or packaging:

- **[docs/FRESH_CLONE_REGENERATION.md](docs/FRESH_CLONE_REGENERATION.md)**
  — prerequisites, LFS, licensed Fab assets, CC0 sources, generated
  materials/sprites/audio, font subset, PAL cook label, build/test,
  and packaging verification, in dependency order.

Short version:

```powershell
git lfs install
git clone <repo-url>
cd nightmare
git lfs pull
copy ue.local.env.example ue.local.env   # then set UE_ROOT
.\Scripts\build_and_test.ps1 -SkipTests  # compile first
# ... regenerate/import local assets per docs/FRESH_CLONE_REGENERATION.md ...
.\Scripts\build_and_test.ps1             # build + Automation tests
.\Scripts\run_acceptance.ps1             # headless acceptance harness
```

## Other docs

- `docs/PROGRESS_AND_BACKLOG.md` — milestone history and backlog
- `docs/SETUP_PHASES.md` — engine/toolchain setup phases
- `docs/MULTIPLAYER_STEAM.md` — Steam session/lobby design
- `docs/DESTRUCTIBLE_OBJECTS_2026-12-30.md` — destructible inventory
- `ThirdParty/CC0/SOURCES.md` — CC0 asset sources and licences
