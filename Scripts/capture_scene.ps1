# Art-pipeline scene capture: renders L_Dev from a camera via
# SceneCapture2D (NightmareCaptureSubsystem) and writes a PNG.
# Runs as nightmare-agent over SSH; no desktop Editor needed.
[CmdletBinding()]
param(
    [string]$OutName = "capture.png",
    [string]$Loc = "-2500,-2500,1500",
    [string]$Rot = "-30,45,0",
    [int]$TimeoutSeconds = 180
)
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$EditorExe = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$UProject = Join-Path $ProjectRoot "Nightmare.uproject"
$OutDir = Join-Path $ProjectRoot "Saved\LoopEngineering"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutPath = Join-Path $OutDir $OutName
$LogPath = Join-Path $OutDir "capture.log"

$Args = @(
    "`"$UProject`"",
    "-game",
    "-RenderOffScreen",
    "-unattended", "-nosound", "-nosplash", "-nop4",
    "-NightmareCapture",
    "-abslog=`"$LogPath`""
)
$env:NIGHTMARE_CAPTURE_PATH = $OutPath
$env:NIGHTMARE_CAPTURE_LOC = $Loc
$env:NIGHTMARE_CAPTURE_ROT = $Rot
Write-Host "Launching capture: $OutPath loc=$Loc rot=$Rot"
$Proc = Start-Process -FilePath $EditorExe -ArgumentList $Args -PassThru
if (-not $Proc.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
    Write-Host "CAPTURE TIMEOUT"
    exit 1
}
if (Test-Path $OutPath) {
    $Item = Get-Item $OutPath
    Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
    exit 0
}
Write-Host "CAPTURE FAIL no output; see $LogPath"
exit 1
