$ErrorActionPreference = "Continue"
Set-Location "D:\DDD\agent\nightmare"
whoami
tar xzf weapon_batch8.tgz
Get-ChildItem Source\Nightmare -Recurse -File | ForEach-Object { $_.LastWriteTime = Get-Date }
powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\build_and_test.ps1"
Write-Host "BUILD_EXIT:$LASTEXITCODE"
if ($LASTEXITCODE -eq 0) {
  powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\capture_scene.ps1" -Weapon -OutName weapon_row6.png -Delay 5 -Loc "-150,-1180,270" -Rot "-4,90,0"
}
