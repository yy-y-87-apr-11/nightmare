# Minimal Windows package: IoStore+pak compressed, cook only
# L_Dev + PAL_NightmareCook closure. Run as nightmare-agent, Editor closed.
# -nozenstore: Zen local store quota returned 507 Insufficient Storage
# during full cook (2026-12-26), cook to Saved/Cooked instead.
#
# -Config Shipping (default): release package, no log file (UE Shipping
# defines NO_LOGGING; NETDIAG does not exist in the artifact).
# -Config Development: diagnostic package, UE_LOG writes
# Nightmare\Saved\Logs\Nightmare.log inside the package so NETDIAG
# lobby/search lines can be read after a friend test.
param(
  [ValidateSet('Shipping', 'Development')]
  [string]$Config = 'Shipping'
)
$ErrorActionPreference = 'Continue'
$log = 'D:\DDD\agent\package-out\package.log'
New-Item -ItemType Directory -Force 'D:\DDD\agent\package-out' | Out-Null
# UAT archive copies staged files over the existing Windows folder without
# deleting removed ones; stale DLLs from disabled plugins (DirectML/ONNX,
# 34MB) survived a repack on 2026-12-27. Clean the archive target first.
if (Test-Path 'D:\DDD\agent\package-out\Windows') {
  Remove-Item 'D:\DDD\agent\package-out\Windows' -Recurse -Force
}
& 'D:\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat' BuildCookRun `
  -project='D:\DDD\agent\nightmare\Nightmare.uproject' `
  -noP4 -platform=Win64 "-clientconfig=$Config" `
  -cook -build -stage -pak -iostore -compressed -nodebuginfo -nozenstore `
  -archive -archivedirectory='D:\DDD\agent\package-out' `
  -unattended -utf8output *> $log
$uatExit = $LASTEXITCODE
if ($uatExit -eq 0) {
  # DirectoriesToAlwaysStageAsNonUFS did not stage project-root ThirdParty
  # (paths are Content-relative); copy loose fonts deterministically.
  $fontDst = 'D:\DDD\agent\package-out\Windows\Nightmare\ThirdParty\Fonts'
  New-Item -ItemType Directory -Force $fontDst | Out-Null
  Copy-Item 'D:\DDD\agent\nightmare\ThirdParty\Fonts\*.ttf' $fontDst -Force
  # steam_appid.txt beside the exe enables the Steam overlay / direct
  # SteamAPI init. Lobby advertisement itself uses SteamDevAppId from
  # Config and works without it (verified 2026-12-29 against a friend's
  # UE package with no txt); copy to both exe dir and package root.
  $appidSrc = 'D:\DDD\agent\nightmare\steam_appid.txt'
  Copy-Item $appidSrc 'D:\DDD\agent\package-out\Windows\Nightmare\Binaries\Win64\steam_appid.txt' -Force
  Copy-Item $appidSrc 'D:\DDD\agent\package-out\Windows\steam_appid.txt' -Force
}
"EXIT=$uatExit CONFIG=$Config" | Out-File 'D:\DDD\agent\package-out\package.exit' -Encoding ascii
