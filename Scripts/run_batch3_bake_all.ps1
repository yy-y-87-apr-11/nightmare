whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
Remove-Item (Join-Path $Root 'Content\Art\Characters\GASPPrototype\RetargetedSurvivorAim') -Recurse -Force -ErrorAction SilentlyContinue
$Cmd = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_bake_all.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_bake_all.log')" | Out-Null
Write-Host "BAKEALL EXIT=$LASTEXITCODE"
