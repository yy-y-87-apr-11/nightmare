# Dual-instance listen-server verification (2026-12-27 net batch).
# Same PC, two -game -NullRHI processes, IpNetDriver fallback via
# -nosteam (SteamSockets unavailable -> fallback driver). This proves
# host/join + replication + Server RPCs on one machine; it does NOT
# prove Steam session/relay or true two-machine play.
# Run as nightmare-agent in the agent clone after build_and_test.
[CmdletBinding()]
param(
    [int]$Port = 17777,
    [int]$TimeoutSeconds = 240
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
$HostLog = Join-Path $OutDir "netdual_host_$Stamp.log"
$ClientLog = Join-Path $OutDir "netdual_client_$Stamp.log"
$SummaryPath = Join-Path $OutDir "netdual_$Stamp.summary.txt"

$HostArgs = @("`"$UProject`"", "/Game/Map/L_Dev?listen", "-game", "-NullRHI",
    "-unattended", "-nosound", "-nosplash", "-nop4", "-nosteam",
    "-port=$Port", "-NightmareNetHost", "-abslog=`"$HostLog`"")
$HostProc = Start-Process -FilePath $EditorExe -ArgumentList $HostArgs -PassThru
Write-Host "HOST pid=$($HostProc.Id) log=$HostLog"
Start-Sleep -Seconds 20
$ClientArgs = @("`"$UProject`"", "127.0.0.1:$Port", "-game", "-NullRHI",
    "-unattended", "-nosound", "-nosplash", "-nop4", "-nosteam",
    "-NightmareNetClient", "-abslog=`"$ClientLog`"")
$ClientProc = Start-Process -FilePath $EditorExe -ArgumentList $ClientArgs -PassThru
Write-Host "CLIENT pid=$($ClientProc.Id) log=$ClientLog"

$Deadline = (Get-Date).AddSeconds($TimeoutSeconds)
while ((Get-Date) -lt $Deadline) {
    if ($HostProc.HasExited -and $ClientProc.HasExited) { break }
    Start-Sleep -Seconds 2
}
foreach ($P in @($ClientProc, $HostProc)) {
    if ($P -and -not $P.HasExited) {
        Write-Host "Timeout: killing pid=$($P.Id)"
        Stop-Process -Id $P.Id -Force -ErrorAction SilentlyContinue
    }
}
Start-Sleep -Seconds 2

function Get-NetTestLines($Path) {
    if (-not (Test-Path $Path)) { return @() }
    return @(Select-String -Path $Path -Pattern "NETTEST" | ForEach-Object { $_.Line })
}
$HostLines = Get-NetTestLines $HostLog
$ClientLines = Get-NetTestLines $ClientLog
$All = @($HostLines) + @($ClientLines)
$Pass = @($All | Where-Object { $_ -match "NETTEST PASS" }).Count
$Fail = @($All | Where-Object { $_ -match "NETTEST FAIL" }).Count
$Done = @($All | Where-Object { $_ -match "NETTEST DONE" }).Count
# Crate counts must match across machines (duplicate-prop detector).
$HostCrates = $null; $ClientCrates = $null
foreach ($L in $HostLines) { if ($L -match "host-crates count=(\d+)") { $HostCrates = [int]$Matches[1] } }
foreach ($L in $ClientLines) { if ($L -match "client-crates count=(\d+)") { $ClientCrates = [int]$Matches[1] } }
$CrateMatch = ($null -ne $HostCrates) -and ($HostCrates -eq $ClientCrates)
$Summary = @(
    "pass=$Pass", "fail=$Fail", "done=$Done",
    "host_crates=$HostCrates", "client_crates=$ClientCrates", "crate_match=$CrateMatch",
    "host_log=$HostLog", "client_log=$ClientLog",
    "--- host NETTEST ---") + $HostLines + @("--- client NETTEST ---") + $ClientLines
Set-Content -Path $SummaryPath -Value $Summary -Encoding ascii
$Summary | ForEach-Object { Write-Host $_ }
if ($Done -ne 2 -or $Fail -gt 0 -or -not $CrateMatch) { exit 1 }
exit 0
