# Fog / dispersed-items / pickup-label verification captures.
# FogView + LabelView are viewport screenshots from the player camera
# (label billboards aim at it; a SceneCapture from another side cannot
# judge mirroring). Dispersed is a NOFOG top-down SceneCapture after
# filling the item spawner to its alive cap (DISPERSEDCAP log lines).
# Run as nightmare-agent; -Round r1|r2 prefixes file names.
[CmdletBinding()]
param([string]$Round = "r1")
$ErrorActionPreference = "Continue"
Set-Location (Split-Path -Parent $PSScriptRoot)
$OutDir = "Saved\LoopEngineering"
$Shots = @(
    @{ Name = "fog_spawn"; Params = @{ FogView = $true; ResX = 1280; ResY = 720; Delay = 14.0 } },
    @{ Name = "dispersed_overview"; Params = @{ Dispersed = $true; NoFog = $true; Loc = "0,0,2600"; Rot = "-90,90,0"; Delay = 8.0 } },
    @{ Name = "labels_player_view"; Params = @{ LabelView = $true; ResX = 1280; ResY = 720; Delay = 14.0 } }
)
$Failed = @()
foreach ($Shot in $Shots) {
    $OutName = "fogitem_${Round}_$($Shot.Name).png"
    Write-Host "=== SHOT $OutName ==="
    $ShotParams = $Shot.Params
    & .\Scripts\capture_scene.ps1 -OutName $OutName @ShotParams -TimeoutSeconds 300
    $Code = $LASTEXITCODE
    Copy-Item "$OutDir\capture.log" "$OutDir\fogitem_${Round}_$($Shot.Name).log" -Force -ErrorAction SilentlyContinue
    $Png = Join-Path $OutDir $OutName
    if ($Code -ne 0 -or -not (Test-Path $Png)) {
        Write-Host "SHOT FAIL $OutName code=$Code"
        $Failed += $OutName
    } else {
        Write-Host "SHOT OK $OutName $((Get-Item $Png).Length) bytes"
    }
}
if ($Failed.Count -gt 0) {
    Write-Host "CAPTURES FAILED: $($Failed -join ', ')"
    exit 1
}
Write-Host "CAPTURES OK round=$Round count=$($Shots.Count)"
exit 0
