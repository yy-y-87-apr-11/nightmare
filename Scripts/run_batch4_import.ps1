# Batch 4: import self-made CC0 decals headless, grep material compile.
$ErrorActionPreference = "Continue"
whoami
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
$Editor = Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue
if ($Editor) { $Editor | Select-Object ProcessName, Id | Format-Table -AutoSize; Write-Host "EDITOR_RUNNING abort"; exit 2 }
Write-Host "EDITOR_NOT_RUNNING"
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$Cmd = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Log = Join-Path $Root "Saved\LoopEngineering\batch4_import.log"
New-Item -ItemType Directory -Force (Split-Path $Log) | Out-Null
$ScriptPath = Join-Path $Root "Scripts\import_selfmade_decals.py"
& $Cmd (Join-Path $Root "Nightmare.uproject") -run=pythonscript "-script=$ScriptPath" -unattended -nosplash -nop4 "-abslog=$Log" | Out-Null
Write-Host "IMPORT_EXIT $LASTEXITCODE"
Select-String -Path $Log -Pattern "SELFMADE|Failed to compile|shader.*error|LogMaterial.*Error|Material.*failed|Error:" |
  ForEach-Object { $_.Line } | Select-Object -Last 60
Get-ChildItem (Join-Path $Root "Content\Art\Decals") -Recurse -Filter *.uasset |
  Select-Object Name, Length | Format-Table -AutoSize
