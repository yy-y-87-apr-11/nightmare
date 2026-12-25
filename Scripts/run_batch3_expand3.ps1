# Batch 3 expand recovery: FL clip was left with a broken skeleton
# reference by the first failed rename; delete it + tmp tree, re-copy
# FL and rig files to original package paths, rerun expand + probe2.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
Remove-Item (Join-Path $Root 'Content\Art\Characters\GASPPrototype\SourceUEFN\Animations\Walk\M_Neutral_Walk_Loop_FL.uasset') -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $Root 'Content\Art\Characters\GASPPrototype\SourceUEFN2') -Recurse -Force -ErrorAction SilentlyContinue
$SrcBase = 'D:\DDD\agent\GameAnimationSample\Content\Characters\UEFN_Mannequin'
$DstBase = Join-Path $Root 'Content\Characters\UEFN_Mannequin'
foreach ($Rel in 'Animations\Walk\M_Neutral_Walk_Loop_FL.uasset',
                 'Meshes\SK_UEFN_Mannequin.uasset',
                 'Meshes\SKM_UEFN_Mannequin.uasset',
                 'Rigs\IK_UEFN_Mannequin.uasset') {
  $Dst = Join-Path $DstBase $Rel
  New-Item -ItemType Directory -Force (Split-Path $Dst) | Out-Null
  Copy-Item (Join-Path $SrcBase $Rel) $Dst -Force
  Write-Host "COPIED $Rel"
}
$Cmd = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_expand.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_expand3.log')" | Out-Null
Write-Host "EXPAND EXIT=$LASTEXITCODE"
& $Cmd (Join-Path $Root 'Nightmare.uproject') -run=pythonscript `
  '-script=D:/DDD/agent/nightmare/Scripts/gasp_batch3_probe2.py' `
  -unattended -nosplash -nop4 `
  "-abslog=$(Join-Path $LogDir 'batch3_probe2.log')" | Out-Null
Write-Host "PROBE2 EXIT=$LASTEXITCODE"
Write-Host 'BATCH3 EXPAND3 DONE'
