whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
$Cmd = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_probe_land.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_probe_land.log')" | Out-Null
Write-Host "LANDPROBE EXIT=$LASTEXITCODE"
