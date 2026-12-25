# 2026-12-25: 2F items, number-key direct use, stronger shallow red.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
    Tee-Object (Join-Path $LogDir 'items_keys_red_build_tests.log')
  Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'acceptance') {
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 300 *>&1 |
    Tee-Object (Join-Path $LogDir 'items_keys_red_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $env:NIGHTMARE_FOG_VARIANT = 'gameplay240'
  & .\Scripts\capture_scene.ps1 -OutName 'items_keys_red_fog_late.png' -PlayerView -Loc '0,-1200,190' -Rot '-4,90,0' -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE fog_late"
  Copy-Item 'Saved\LoopEngineering\capture.log' 'Saved\LoopEngineering\items_keys_red_fog_late.log' -Force -ErrorAction SilentlyContinue
  Select-String -Path 'Saved\LoopEngineering\items_keys_red_fog_late.log' -Pattern 'FOGCAP|ITEMSPAWN second-floor|GPUCrash' -ErrorAction SilentlyContinue |
    Select -Last 15 | ForEach-Object { Write-Host $_.Line }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
  & .\Scripts\capture_scene.ps1 -OutName 'items_keys_red_hud.png' -PlayerView -Loc '0,-1200,190' -Rot '-4,90,0' -ResX 1280 -ResY 720 -Delay 10.0 -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE hud"
  Copy-Item 'Saved\LoopEngineering\capture.log' 'Saved\LoopEngineering\items_keys_red_hud.log' -Force -ErrorAction SilentlyContinue
  Select-String -Path 'Saved\LoopEngineering\items_keys_red_hud.log' -Pattern 'ITEMSPAWN second-floor|GPUCrash' -ErrorAction SilentlyContinue |
    Select -Last 15 | ForEach-Object { Write-Host $_.Line }
}
Write-Host 'ITEMS KEYS RED DONE'
