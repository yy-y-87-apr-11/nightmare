# FabLibrary decals: bounded copy DirtGrimeFree (no maps/showcase),
# import Megascans texture sets, cap textures, grep material compile.
$ErrorActionPreference = "Continue"
whoami
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
$Editor = Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue
if ($Editor) { $Editor | Select-Object ProcessName, Id | Format-Table -AutoSize; Write-Host "EDITOR_RUNNING abort"; exit 2 }
Write-Host "EDITOR_NOT_RUNNING"
$Src = "D:\DDD\agent\FabLibrary\20 Free Dirt & Grime Decals-6a16a914\Content\DirtGrimeFree"
$Dst = Join-Path $Root "Content\DirtGrimeFree"
foreach ($Sub in @("Instances", "Materials", "Textures")) {
  robocopy (Join-Path $Src $Sub) (Join-Path $Dst $Sub) /E /NFL /NDL /NJH /NJS | Out-Null
  Write-Host "COPY $Sub robocopy=$LASTEXITCODE"
}
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$Cmd = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Log = Join-Path $Root "Saved\LoopEngineering\fablibrary_import.log"
New-Item -ItemType Directory -Force (Split-Path $Log) | Out-Null
$ScriptPath = Join-Path $Root "Scripts\import_fablibrary_decals.py"
& $Cmd (Join-Path $Root "Nightmare.uproject") -run=pythonscript "-script=$ScriptPath" -unattended -nosplash -nop4 "-abslog=$Log" | Out-Null
Write-Host "IMPORT_EXIT $LASTEXITCODE"
Select-String -Path $Log -Pattern "FABDECAL|Failed to compile|shader.*error|LogMaterial.*Error|Material.*failed" |
  ForEach-Object { $_.Line } | Select-Object -Last 40
Get-ChildItem (Join-Path $Root "Content\Art\Decals\Megascans") -Recurse -Filter *.uasset |
  Select-Object Name, Length | Format-Table -AutoSize
Get-ChildItem $Dst -Recurse -File | Measure-Object Length -Sum |
  ForEach-Object { Write-Host ("DIRT files={0} MB={1}" -f $_.Count, [math]::Round($_.Sum/1MB,1)) }
cd $Root; git check-ignore Content/DirtGrimeFree Content/Art/Decals/Megascans
