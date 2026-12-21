# Art-pipeline scene capture: renders L_Dev from a camera via
# SceneCapture2D (NightmareCaptureSubsystem) and writes a PNG.
# Runs as nightmare-agent over SSH; no desktop Editor needed.
[CmdletBinding()]
param(
    [string]$OutName = "capture.png",
    [string]$Loc = "-2500,-2500,1500",
    [string]$Rot = "-30,45,0",
    [int]$TimeoutSeconds = 180,
    # Spawn Stamina/Speed/Jump pickups in a row on the lot (hover height,
    # frozen spin) + 180cm reference column, log PICKUPCAP mesh/bounds.
    [switch]$Pickups,
    # Spawn walk/run players + shamble/attack enemies in a row and log
    # ANIMCAP limb-bone samples proving skeletal animation playback.
    [switch]$Anim,
    # Disable fog in the capture only (fence top-down verification).
    [switch]$NoFog,
    [switch]$Companions,
    # HUD viewport screenshot: filled inventory + toast (UMG).
    [switch]$Hud,
    [double]$Delay = 5.0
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
if ($Pickups) {
    $env:NIGHTMARE_CAPTURE_PICKUPS = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "460,-1010,320" }
    if ($Rot -eq "-30,45,0") { $Rot = "-16,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_PICKUPS -ErrorAction SilentlyContinue
}
if ($NoFog) {
    $env:NIGHTMARE_CAPTURE_NOFOG = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_NOFOG -ErrorAction SilentlyContinue
}
if ($Anim) {
    $env:NIGHTMARE_CAPTURE_ANIM = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "0,-1020,280" }
    if ($Rot -eq "-30,45,0") { $Rot = "-6,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_ANIM -ErrorAction SilentlyContinue
}
if ($Companions) {
    $env:NIGHTMARE_CAPTURE_COMPANIONS = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "0,-1500,420" }
    if ($Rot -eq "-30,45,0") { $Rot = "-14,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_COMPANIONS -ErrorAction SilentlyContinue
}
if ($Hud) {
    $env:NIGHTMARE_CAPTURE_HUD = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_HUD -ErrorAction SilentlyContinue
}
$env:NIGHTMARE_CAPTURE_DELAY = "$Delay"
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
if ((Test-Path $LogPath)) {
    Select-String -Path $LogPath -Pattern "PICKUPCAP|ANIMCAP|COMPANIONCAP|HUDCAP|HUDTOAST|CAPTURE|FENCE|PICKUP visual" | ForEach-Object { Write-Host $_.Line }
}
if (Test-Path $OutPath) {
    $Item = Get-Item $OutPath
    Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
    exit 0
}
Write-Host "CAPTURE FAIL no output; see $LogPath"
exit 1
