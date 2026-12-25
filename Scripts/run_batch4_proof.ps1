# Batch 4 proof shots: close down-looks at known decal spots.
$ErrorActionPreference = "Continue"
whoami
$Root = Split-Path -Parent $PSScriptRoot
$Out = Join-Path $Root "Saved\LoopEngineering\batch4_r3"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Shots = @(
  @{Name="hotel_threshold_close"; Loc="-1100,-780,190"; Rot="-32,90,0"},
  @{Name="hotel_wall_close"; Loc="-1450,-680,190"; Rot="-4,90,0"},
  @{Name="backyard_drag_close"; Loc="-1250,1620,190"; Rot="-30,90,0"},
  @{Name="street_pool_close"; Loc="320,-1250,190"; Rot="-30,90,0"}
)
foreach ($S in $Shots) {
  $Png = "batch4_r3_$($S.Name).png"
  & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -PlayerView -Loc $S.Loc -Rot $S.Rot -Delay 18 -TimeoutSeconds 240
  $Src = Join-Path $Root "Saved\LoopEngineering\$Png"
  if (Test-Path $Src) { Copy-Item $Src (Join-Path $Out $Png) -Force }
  Write-Host "SHOT DONE $($S.Name)"
}
Write-Host "BATCH4 PROOF DONE"
