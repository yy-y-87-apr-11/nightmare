$ErrorActionPreference = "Continue"
Set-Location "D:\DDD\agent\nightmare"
& "D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\DDD\agent\nightmare\Nightmare.uproject" -run=pythonscript -script="D:/DDD/agent/nightmare/Scripts/import_weapon.py" -unattended -nosplash -nop4 -abslog="D:\DDD\agent\nightmare\Saved\LoopEngineering\weapon_import.log"
Write-Host "IMPORT_EXIT:$LASTEXITCODE"
Select-String -Path "Saved\LoopEngineering\weapon_import.log" -Pattern "WEAPON" | ForEach-Object { Write-Host $_.Line }
