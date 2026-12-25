# Volumetric Fog Extinction Scale isolated comparison captures only.
# Gameplay fog unchanged; capture variant pins density 0.50 / Start250 /
# inscattering (0.34,0.40,0.46) / falloff 0.0035 and varies extinction.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -SkipTests *>&1 |
    Tee-Object (Join-Path $LogDir 'fog_extinction_build.log')
  Write-Host "BUILD EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $shots = @(
    @{ Name="ext01"; Env="ext1" },
    @{ Name="ext04_current"; Env="ext4" },
    @{ Name="ext08"; Env="ext8" },
    @{ Name="ext16"; Env="ext16" }
  )
  foreach ($s in $shots) {
    $out = "fog_extinction_$($s.Name).png"
    Write-Host "=== SHOT $out env=$($s.Env) ==="
    $env:NIGHTMARE_FOG_VARIANT = $s.Env
    & .\Scripts\capture_scene.ps1 -OutName $out -PlayerView -Loc "0,-1200,190" -Rot "-4,90,0" -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\fog_extinction_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\fog_extinction_$($s.Name).log" -Pattern 'FOGVARIANT|FOGCAP|GPUCrash|Video memory|Failed to compile|shader.*error' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
}
Write-Host 'FOG EXTINCTION COMPARE DONE'
