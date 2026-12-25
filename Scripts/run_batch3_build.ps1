# Batch 3: build + automation tests + acceptance, logs to
# Saved\LoopEngineering\batch3_*.log
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
& (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
  Tee-Object (Join-Path $LogDir 'batch3_build_tests.log')
Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
& (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 240 *>&1 |
  Tee-Object (Join-Path $LogDir 'batch3_acceptance.log')
Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
Write-Host 'BATCH3 BUILD DONE'
