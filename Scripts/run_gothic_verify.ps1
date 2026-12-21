$ErrorActionPreference = "Continue"
Set-Location "D:\DDD\agent\nightmare"
whoami
tar xzf gothic_batch.tgz
Get-ChildItem Source\Nightmare -Recurse -File | ForEach-Object { $_.LastWriteTime = Get-Date }
powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\build_and_test.ps1" -RunTests
Write-Host "BUILD_TEST_EXIT:$LASTEXITCODE"
if ($LASTEXITCODE -eq 0) {
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Menu -OutName menu_gothic4_1280.png -ResX 1280 -ResY 720
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Menu -OutName menu_gothic4_800.png -ResX 800 -ResY 600
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Hud -OutName hud_gothic4.png -ResX 1280 -ResY 720
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -WeaponPose -OutName weapon_pose3_side.png -Loc "-280,-1400,280" -Rot "-6,90,0" -Delay 5
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -WeaponPose -OutName weapon_pose3_front.png -Loc "250,-850,300" -Rot "-6,180,0" -Delay 5
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -WeaponPose -OutName weapon_pose3_back.png -Loc "-800,-850,320" -Rot "-8,0,0" -Delay 5
}
