# Headless acceptance run (route 1): launches the game standalone with the
# -NightmareAcceptance harness, which drives U1-U8 flow, logs
# ACCEPTANCE PASS/FAIL lines, takes screenshots, and quits.
# Run as nightmare-agent in the agent clone; no desktop Editor needed.
[CmdletBinding()]
param(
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
$Stamp = Get-Date -Format yyyyMMdd_HHmmss
$LogPath = Join-Path $OutDir "acceptance_$Stamp.log"
$SummaryPath = Join-Path $OutDir "acceptance_$Stamp.summary.txt"

$Args = @(
    "`"$UProject`"",
    "-game",
    # SSH session has no DXGI swapchain (DXGI_ERROR_NOT_CURRENTLY_AVAILABLE,
    # verified 2026-12-20); NullRHI runs full game logic/UI state without
    # rendering, so screenshots are unavailable in this mode.
    "-NullRHI",
    "-unattended", "-nosound", "-nosplash", "-nop4",
    "-NightmareAcceptance",
    "-abslog=`"$LogPath`""
)
Write-Host "Launching: $EditorExe $($Args -join ' ')"
$Proc = Start-Process -FilePath $EditorExe -ArgumentList $Args -PassThru
if (-not $Proc.WaitForExit($TimeoutSeconds * 1000)) {
    Write-Host "Timeout after $TimeoutSeconds s; killing editor process."
    Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
}

$Lines = @()
if (Test-Path $LogPath) {
    $Lines = Select-String -Path $LogPath -Pattern "ACCEPTANCE" | ForEach-Object { $_.Line }
}
$Pass = @($Lines | Where-Object { $_ -match "ACCEPTANCE PASS" }).Count
$Fail = @($Lines | Where-Object { $_ -match "ACCEPTANCE FAIL" }).Count
$Done = @($Lines | Where-Object { $_ -match "ACCEPTANCE DONE" }).Count
$Summary = @(
    "pass=$Pass",
    "fail=$Fail",
    "done=$Done",
    "log=$LogPath",
    "--- acceptance lines ---"
) + $Lines
Set-Content -Path $SummaryPath -Value $Summary -Encoding ascii
$Summary | ForEach-Object { Write-Host $_ }
if ($Done -eq 0 -or $Fail -gt 0) { exit 1 }
exit 0
