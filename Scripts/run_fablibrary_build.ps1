# FabLibrary decals: build + automation tests + acceptance.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
& (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
  Tee-Object (Join-Path $LogDir 'fablibrary_build_tests.log')
Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
& (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 240 *>&1 |
  Tee-Object (Join-Path $LogDir 'fablibrary_acceptance.log')
Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
Write-Host 'FABLIBRARY BUILD DONE'
