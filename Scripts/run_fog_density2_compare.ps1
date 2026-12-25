# Fog density wider comparison captures only; gameplay fog unchanged.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -SkipTests *>&1 |
    Tee-Object (Join-Path $LogDir 'fog_density2_build.log')
  Write-Host "BUILD EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $shots = @(
    @{ Name="dens050_current"; Env="dens050" },
    @{ Name="dens035_red_dark"; Env="dens035red" },
    @{ Name="dens030_red_dark"; Env="dens030red" },
    @{ Name="dens025_red_dark"; Env="dens025red" }
  )
  foreach ($s in $shots) {
    $out = "fog_density2_$($s.Name).png"
    Write-Host "=== SHOT $out env=$($s.Env) ==="
    $env:NIGHTMARE_FOG_VARIANT = $s.Env
    & .\Scripts\capture_scene.ps1 -OutName $out -PlayerView -Loc "0,-1200,190" -Rot "-4,90,0" -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\fog_density2_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\fog_density2_$($s.Name).log" -Pattern 'FOGVARIANT|FOGCAP|GPUCrash|Video memory|Failed to compile|shader.*error' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
}
Write-Host 'FOG DENSITY2 COMPARE DONE'
