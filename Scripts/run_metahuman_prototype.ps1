whoami
$ErrorActionPreference = 'Continue'
$logDir = 'D:\DDD\agent\nightmare\Saved\LoopEngineering'
New-Item -ItemType Directory -Force $logDir | Out-Null
& 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'D:\DDD\agent\nightmare\Nightmare.uproject' `
  -run=pythonscript `
  -script='D:/DDD/agent/nightmare/Scripts/create_metahuman_prototype.py' `
  -unattended -nosplash -nop4 `
  -abslog='D:\DDD\agent\nightmare\Saved\LoopEngineering\metahuman_prototype2.log'
Write-Output "EXIT=$LASTEXITCODE"
