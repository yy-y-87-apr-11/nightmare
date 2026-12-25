# Batch 3 expand v2 + probe2, synchronous (remote keeps running
# even if SSH drops; poll the logs afterwards).
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
$Cmd = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_expand.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_expand2.log')" | Out-Null
Write-Host "EXPAND EXIT=$LASTEXITCODE"
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_probe2.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_probe2.log')" | Out-Null
Write-Host "PROBE2 EXIT=$LASTEXITCODE"
Write-Host 'BATCH3 EXPAND2+PROBE2 DONE'
