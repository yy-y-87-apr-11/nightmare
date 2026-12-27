# Minimal Windows package: Shipping, IoStore+pak compressed, cook only
# L_Dev + PAL_NightmareCook closure. Run as nightmare-agent, Editor closed.
# -nozenstore: Zen local store quota returned 507 Insufficient Storage
# during full cook (2026-12-26), cook to Saved/Cooked instead.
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
  -noP4 -platform=Win64 -clientconfig=Shipping `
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
}
"EXIT=$uatExit" | Out-File 'D:\DDD\agent\package-out\package.exit' -Encoding ascii
