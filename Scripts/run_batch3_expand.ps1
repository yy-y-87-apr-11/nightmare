# Batch 3: backup retargeted assets, bounded file-copy of the 12
# missing GASP 8-way loop clips (exact .uasset files, package paths
# preserved), then editor rename + retarget + probe via Python.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force $LogDir | Out-Null

Compress-Archive -Path (Join-Path $Root 'Content\Art\Characters\GASPPrototype\RetargetedSurvivor') `
  -DestinationPath (Join-Path $LogDir 'batch3_retargeted_backup.zip') -Force
Write-Host 'BACKUP DONE'

foreach ($G in 'Walk', 'Run') {
  foreach ($D in 'FL', 'FR', 'RR', 'BL', 'BR', 'B') {
    $Name = "M_Neutral_${G}_Loop_${D}.uasset"
    $Src = "D:\DDD\agent\GameAnimationSample\Content\Characters\UEFN_Mannequin\Animations\$G\$Name"
    $DstDir = Join-Path $Root "Content\Characters\UEFN_Mannequin\Animations\$G"
    New-Item -ItemType Directory -Force $DstDir | Out-Null
    Copy-Item $Src $DstDir -Force
    Write-Host "COPIED $G $D $((Get-Item (Join-Path $DstDir $Name)).Length)"
  }
}

$Cmd = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  "-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_expand.py" `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_expand.log')" | Out-Null
Write-Host "EXPAND EXIT=$LASTEXITCODE"
Select-String -Path (Join-Path $LogDir 'batch3_expand.log') -Pattern 'EXPAND|Error:' |
  ForEach-Object { $_.Line }

& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  "-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_probe.py" `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_probe.log')" | Out-Null
Write-Host "PROBE EXIT=$LASTEXITCODE"
Select-String -Path (Join-Path $LogDir 'batch3_probe.log') -Pattern 'PROBE' |
  ForEach-Object { $_.Line }
Write-Host 'BATCH3 EXPAND+PROBE DONE'
