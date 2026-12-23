# Whole-batch verification (2026-12-23): Hotel 1.0 + 54x44 venue +
# backyard, face-mouse strafe, animated menu backdrop, Mobility roots,
# tick throttling, fog 0.50, frame-time profile.
# Run as nightmare-agent in the agent clone with NO desktop Editor open
# (the user's Editor holds the LiveCoding mutex + module DLL and UBT
# fails with UnauthorizedAccessException on Global\LiveCoding_*).
# Stages: build+tests, acceptance, captures, mobility log scan, perf.
# -SkipBuild/-SkipAcceptance allow re-running captures only.
[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$SkipAcceptance,
    [switch]$SkipPerf
)
$ErrorActionPreference = "Continue"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$OutDir = Join-Path $ProjectRoot "Saved\LoopEngineering"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$Results = @()

function Record($Name, $Code) {
    $script:Results += "$Name exit=$Code"
    Write-Host "=== $Name exit=$Code ==="
}

if (-not $SkipBuild) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build_and_test.ps1") -RunTests
    Record "build_and_tests" $LASTEXITCODE
    if ($LASTEXITCODE -ne 0) { $Results | ForEach-Object { Write-Host $_ }; exit 1 }
}
if (-not $SkipAcceptance) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "run_acceptance.ps1")
    Record "acceptance" $LASTEXITCODE
}

$Cap = Join-Path $PSScriptRoot "capture_scene.ps1"
function Shot($Name, $Extra) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $Cap -OutName "batch_$Name.png" @Extra
    Record "capture_$Name" $LASTEXITCODE
    $Log = Join-Path $OutDir "capture.log"
    if (Test-Path $Log) { Copy-Item $Log (Join-Path $OutDir "batch_$Name.log") -Force }
}

# Animated menu backdrop: two frames 4s apart (fog bands/dust drift).
Shot "menu_f1" @("-Menu", "-Delay", "3", "-ResX", "1600", "-ResY", "900")
Shot "menu_f2" @("-Menu", "-Delay", "7", "-ResX", "1600", "-ResY", "900")
# Backyard: overview from north (NoFog) + ground level along the strip.
Shot "backyard_overview" @("-NoFog", "-Loc", "0,4600,2800", "-Rot", "-40,-90,0", "-Delay", "6")
Shot "backyard_ground" @("-NoFog", "-Loc", "-1600,1830,380", "-Rot", "-6,18,0", "-Delay", "6")
# Hotel at native 1.0: full facade from the street (NoFog), then the
# same subject through gameplay fog from spawn.
Shot "hotel_full" @("-NoFog", "-Loc", "-1100,-2700,1000", "-Rot", "-16,90,0", "-Delay", "6")
Shot "fog_spawn" @("-FogView", "-Delay", "6", "-ResX", "1600", "-ResY", "900")
# Face-mouse strafe proof (FACECAP log + viewport shot).
Shot "strafe" @("-Strafe", "-Delay", "4", "-ResX", "1600", "-ResY", "900")
# Whole-venue overview: fence rectangle + both buildings + backyard.
Shot "venue_overview" @("-NoFog", "-Loc", "0,-5200,4200", "-Rot", "-42,90,0", "-Delay", "6")

if (-not $SkipPerf) {
    Shot "perf_1080p" @("-Perf", "-Delay", "8", "-ResX", "1920", "-ResY", "1080", "-TimeoutSeconds", "240")
    Shot "perf_720p" @("-Perf", "-Delay", "8", "-ResX", "1280", "-ResY", "720", "-TimeoutSeconds", "240")
}

# Mobility warnings must be absent from every capture/acceptance log.
Write-Host "=== mobility scan ==="
$MobilityHits = Get-ChildItem $OutDir -Filter "batch_*.log" | ForEach-Object {
    Select-String -Path $_.FullName -Pattern "Mobility|DefaultSceneRoot" |
        ForEach-Object { "$($_.Filename): $($_.Line)" }
}
if ($MobilityHits) { $MobilityHits | ForEach-Object { Write-Host $_ } }
else { Write-Host "MOBILITY_CLEAN no hits in batch_*.log" }

Write-Host "=== summary ==="
$Results | ForEach-Object { Write-Host $_ }
Get-ChildItem $OutDir -Filter "batch_*.png" | Select-Object Name, Length | Format-Table -AutoSize
