# PIE 2026-12-25 fix3: gun two-hand seat, blood on recessed walls,
# settlement music audible transition, HUD number-key label.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
    Tee-Object (Join-Path $LogDir 'pie25_fix3_build_tests.log')
  Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'acceptance') {
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 300 *>&1 |
    Tee-Object (Join-Path $LogDir 'pie25_fix3_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
  Select-String -Path (Join-Path $LogDir 'pie25_fix3_acceptance.log') -Pattern 'MUSIC|Acceptance|FAIL' -ErrorAction SilentlyContinue |
    Select-Object -Last 30 | ForEach-Object { Write-Host $_.Line }
}
elseif ($phase -eq 'captures') {
  $shots = @(
    @{ Name="hotel_blood_front"; Loc="-1100,-680,190"; Rot="-3,90,0" },
    @{ Name="hotel_blood_oblique"; Loc="-300,-500,220"; Rot="-4,125,0" },
    @{ Name="common_blood_oblique"; Loc="1900,-100,220"; Rot="-4,55,0" },
    @{ Name="gun_player"; Loc="0,-1200,190"; Rot="-4,90,0" }
  )
  foreach ($s in $shots) {
    $out = "pie25_fix3_$($s.Name).png"
    Write-Host "=== SHOT $out ==="
    & .\Scripts\capture_scene.ps1 -OutName $out -PlayerView -Loc $s.Loc -Rot $s.Rot -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\pie25_fix3_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\pie25_fix3_$($s.Name).log" -Pattern 'wall blood|WEAPON attached|MUSIC|GPUCrash|Failed to compile' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  $out = "pie25_fix3_gun_pose.png"
  Write-Host "=== SHOT $out weaponpose ==="
  & .\Scripts\capture_scene.ps1 -OutName $out -WeaponPose -NoFog -Loc "-280,-1400,300" -Rot "-6,90,0" -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE $out"
}
Write-Host 'PIE25 FIX3 DONE'
