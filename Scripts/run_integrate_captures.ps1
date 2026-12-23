# Integration capture batch: menu, HUD, both buildings (exterior
# overview + interior doorway), boundary fence, spawn clearing, jump
# anim row. Run as nightmare-agent; -Round r1|r2 prefixes file names.
[CmdletBinding()]
param([string]$Round = "r1")
$ErrorActionPreference = "Continue"
Set-Location (Split-Path -Parent $PSScriptRoot)
$OutDir = "Saved\LoopEngineering"
$Shots = @(
    @{ Name = "menu";    Params = @{ Menu = $true; ResX = 1280; ResY = 720 } },
    @{ Name = "hud";     Params = @{ Hud = $true; ResX = 1280; ResY = 720 } },
    @{ Name = "overview"; Params = @{ NoFog = $true; Loc = "0,-2800,1000"; Rot = "-20,90,0"; Delay = 8.0 } },
    @{ Name = "large_interior_door"; Params = @{ NoFog = $true; Loc = "-930,588,340"; Rot = "-10,-90,0"; Delay = 8.0 } },
    @{ Name = "small_interior_door"; Params = @{ NoFog = $true; Loc = "634,650,340"; Rot = "-10,-90,0"; Delay = 8.0 } },
    @{ Name = "fence";   Params = @{ NoFog = $true; Loc = "900,-500,420"; Rot = "-14,-45,0"; Delay = 8.0 } },
    @{ Name = "spawn";   Params = @{ Loc = "0,-700,300"; Rot = "-4,90,0"; Delay = 8.0 } },
    @{ Name = "jump_anim"; Params = @{ Anim = $true; Loc = "-140,-1450,520"; Rot = "-16,90,0"; Delay = 6.0 } }
)
$Failed = @()
foreach ($Shot in $Shots) {
    $OutName = "integrate_${Round}_$($Shot.Name).png"
    Write-Host "=== SHOT $OutName ==="
    $ShotParams = $Shot.Params
    & .\Scripts\capture_scene.ps1 -OutName $OutName @ShotParams -TimeoutSeconds 300
    $Code = $LASTEXITCODE
    Copy-Item "$OutDir\capture.log" "$OutDir\integrate_${Round}_$($Shot.Name).log" -Force -ErrorAction SilentlyContinue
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
