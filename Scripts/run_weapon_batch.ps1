$ErrorActionPreference = "Continue"
Set-Location "D:\DDD\agent\nightmare"
whoami
tar xzf weapon_batch.tgz
Get-ChildItem Source\Nightmare -Recurse -File | ForEach-Object { $_.LastWriteTime = Get-Date }
& "D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\DDD\agent\nightmare\Nightmare.uproject" -run=pythonscript -script="D:/DDD/agent/nightmare/Scripts/import_skeletal_characters.py" -unattended -nosplash -nop4 -abslog="D:\DDD\agent\nightmare\Saved\LoopEngineering\skeletal_import.log"
Write-Host "SKELETAL_IMPORT_EXIT:$LASTEXITCODE"
Select-String -Path "Saved\LoopEngineering\skeletal_import.log" -Pattern "ANIMPROBE.*(Aim|survivor)" | ForEach-Object { Write-Host $_.Line }
powershell -NoProfile -ExecutionPolicy Bypass -File "Scripts\build_and_test.ps1" -RunTests
Write-Host "BUILD_TEST_EXIT:$LASTEXITCODE"
