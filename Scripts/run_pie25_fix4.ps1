whoami
$ErrorActionPreference='Continue'
$Root='D:\DDD\agent\nightmare'; Set-Location $Root
if ($args[0] -eq 'build') {
  & .\Scripts\build_and_test.ps1 -SkipTests *>&1 | Tee-Object Saved\LoopEngineering\pie25_fix4_build.log
  Write-Host "BUILD EXIT=$LASTEXITCODE"
} else {
  Write-Host '=== hotel_blood_oblique ==='
  & .\Scripts\capture_scene.ps1 -OutName pie25_fix4_hotel_blood_oblique.png -PlayerView -Loc "-300,-500,220" -Rot "-4,125,0" -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE hotel"
  Copy-Item Saved\LoopEngineering\capture.log Saved\LoopEngineering\pie25_fix4_hotel.log -Force -ErrorAction SilentlyContinue
  Select-String -Path Saved\LoopEngineering\pie25_fix4_hotel.log -Pattern 'wall blood|fablibrary decals|WEAPON attached|GPUCrash' -ErrorAction SilentlyContinue | Select-Object -First 8 | ForEach-Object {Write-Host $_.Line}
  Write-Host '=== gun_pose ==='
  & .\Scripts\capture_scene.ps1 -OutName pie25_fix4_gun_pose.png -WeaponPose -NoFog -Loc "-280,-1400,300" -Rot "-6,90,0" -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE gun_pose"
  Copy-Item Saved\LoopEngineering\capture.log Saved\LoopEngineering\pie25_fix4_gun_pose.log -Force -ErrorAction SilentlyContinue
  Select-String -Path Saved\LoopEngineering\pie25_fix4_gun_pose.log -Pattern 'WEAPON attached|GPUCrash' -ErrorAction SilentlyContinue | Select-Object -First 8 | ForEach-Object {Write-Host $_.Line}
  Write-Host '=== gun_player ==='
  & .\Scripts\capture_scene.ps1 -OutName pie25_fix4_gun_player.png -PlayerView -Loc "0,-1200,190" -Rot "-4,90,0" -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE gun_player"
  Copy-Item Saved\LoopEngineering\capture.log Saved\LoopEngineering\pie25_fix4_gun_player.log -Force -ErrorAction SilentlyContinue
  Select-String -Path Saved\LoopEngineering\pie25_fix4_gun_player.log -Pattern 'wall blood|WEAPON attached|GPUCrash' -ErrorAction SilentlyContinue | Select-Object -First 8 | ForEach-Object {Write-Host $_.Line}
}
Write-Host 'PIE25 FIX4 DONE'
