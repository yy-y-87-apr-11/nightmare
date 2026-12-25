# Gameplay fog proof: extinction 4->6 + shallow red, density frozen.
# Captures go through FlowGameMode::ApplyRoundVisuals (gameplay0/240).
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
    Tee-Object (Join-Path $LogDir 'fog_gameplay_build_test.log')
  Write-Host "BUILD_TEST EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'acceptance') {
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') *>&1 |
    Tee-Object (Join-Path $LogDir 'fog_gameplay_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $shots = @(
    @{ Name="start_t0"; Env="gameplay0" },
    @{ Name="late_t240"; Env="gameplay240" }
  )
  foreach ($s in $shots) {
    $out = "fog_gameplay_$($s.Name).png"
    Write-Host "=== SHOT $out env=$($s.Env) ==="
    $env:NIGHTMARE_FOG_VARIANT = $s.Env
    & .\Scripts\capture_scene.ps1 -OutName $out -PlayerView -Loc "0,-1200,190" -Rot "-4,90,0" -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\fog_gameplay_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\fog_gameplay_$($s.Name).log" -Pattern 'FOGVARIANT|FOGCAP|ROUND debug|GPUCrash|Video memory|Failed to compile' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
}
Write-Host 'FOG GAMEPLAY DONE'
