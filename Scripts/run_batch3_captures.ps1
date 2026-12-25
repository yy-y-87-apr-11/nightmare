# Batch 3 GASP captures: 8-direction run row + state row, two delays
# each so gait phase differs between rounds.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$Out = Join-Path $Root 'Saved\LoopEngineering\batch3'
New-Item -ItemType Directory -Force $Out | Out-Null
$Shots = @(
  @{Name='batch3_gasp_run8_r1.png'; Gasp=1; Delay=6},
  @{Name='batch3_gasp_states_r1.png'; Gasp=2; Delay=6},
  @{Name='batch3_gasp_run8_r2.png'; Gasp=1; Delay=7.3},
  @{Name='batch3_gasp_states_r2.png'; Gasp=2; Delay=7.3}
)
foreach ($S in $Shots) {
  & (Join-Path $Root 'Scripts\capture_scene.ps1') -OutName $S.Name -Gasp $S.Gasp -NoFog -Loc '0,-2100,780' -Rot '-21,90,0' -Delay $S.Delay -TimeoutSeconds 240
  $Src = Join-Path $Root "Saved\LoopEngineering\$($S.Name)"
  if (Test-Path $Src) { Copy-Item $Src (Join-Path $Out $S.Name) -Force }
  Copy-Item (Join-Path $Root 'Saved\LoopEngineering\capture.log') (Join-Path $Out ($S.Name + '.log')) -Force -ErrorAction SilentlyContinue
  Write-Host "SHOT DONE $($S.Name)"
}
Write-Host 'BATCH3 CAPTURES DONE'
