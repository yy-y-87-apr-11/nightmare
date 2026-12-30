$ErrorActionPreference = "Continue"
Set-Location "D:\DDD\agent\nightmare"
whoami
tar xzf weapon_batch3.tgz
Get-ChildItem Source\Nightmare -Recurse -File | ForEach-Object { $_.LastWriteTime = Get-Date }
powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\build_and_test.ps1" -RunTests
Write-Host "BUILD_TEST_EXIT:$LASTEXITCODE"
if ($LASTEXITCODE -eq 0) {
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\run_acceptance.ps1"
  Write-Host "ACCEPTANCE_EXIT:$LASTEXITCODE"
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Weapon -OutName weapon_row2.png -Delay 5
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Menu -OutName menu2_800x600.png -ResX 800 -ResY 600
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Menu -OutName menu2_1280x720.png -ResX 1280 -ResY 720
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Menu -OutName menu2_1920x1080.png -ResX 1920 -ResY 1080
}
