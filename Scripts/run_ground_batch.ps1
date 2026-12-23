# Ground detail batch: hash check + imports + build/tests/acceptance + captures.
# Run as nightmare-agent in agent clone. Param -Phase imports|build|captures
[CmdletBinding()]
param([string]$Phase = "imports", [string]$Tag = "r1")
$ErrorActionPreference = "Continue"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$EditorCmd = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$UProject = Join-Path $ProjectRoot "Nightmare.uproject"
$OutDir = Join-Path $ProjectRoot "Saved\GroundBatch"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

if ($Phase -eq "hash") {
    foreach ($f in @("Scripts\import_ground_detail_materials.py","Scripts\import_zbrush_terrain.py","Source\Nightmare\NightmareArtSubsystem.cpp","Tools\ZBrush\TerrainBatchTemplate.txt","Scripts\run_zbrush_terrain.ps1")) {
        $h = (Get-FileHash (Join-Path $ProjectRoot $f) -Algorithm SHA256).Hash.ToLower()
        Write-Host "HASH $h $f"
    }
    $ed = Get-Process UnrealEditor,UnrealEditor-Cmd,ZBrush -ErrorAction SilentlyContinue
    if ($ed) { $ed | ForEach-Object { Write-Host "PROC $($_.Name) $($_.Id)" } } else { Write-Host "NO_EDITOR" }
    exit 0
}

if ($Phase -eq "imports") {
    $Failed = $false
    $Scripts = @("import_ground_detail_materials.py", "import_zbrush_terrain.py")
    if ($Tag -eq "groundonly") { $Scripts = @("import_ground_detail_materials.py") }
    foreach ($Script in $Scripts) {
        $LogPath = Join-Path $OutDir ("import_" + [IO.Path]::GetFileNameWithoutExtension($Script) + ".log")
        $ScriptPath = Join-Path $PSScriptRoot $Script
        Write-Host "IMPORT RUN $Script"
        $ArgLine = @(('"' + $UProject + '"'), "-run=pythonscript", ('-script="' + $ScriptPath + '"'),
            "-unattended", "-NullRHI", "-nosound", "-nosplash", "-nop4", ('-abslog="' + $LogPath + '"')) -join ' '
        $Proc = Start-Process -FilePath $EditorCmd -ArgumentList $ArgLine -Wait -PassThru -NoNewWindow
        Write-Host "IMPORT EXIT $Script code=$($Proc.ExitCode)"
        if (Test-Path $LogPath) {
            Select-String -Path $LogPath -Pattern "GROUND DETAIL|ZBRUSH_TERRAIN_IMPORT|LogPython: Error|Traceback" |
                ForEach-Object { Write-Host $_.Line }
        } else { Write-Host "IMPORT NO LOG $Script"; $Failed = $true }
    }
    Get-ChildItem (Join-Path $ProjectRoot "Content\Art\Terrain") -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "TERRAIN_UASSET $($_.Name) $($_.Length)" }
    Get-ChildItem (Join-Path $ProjectRoot "Content\Art\GroundDetail") -Recurse -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "GROUND_UASSET $($_.FullName) $($_.Length)" }
    if ($Failed) { exit 1 }
    Write-Host "IMPORTS DONE"
    exit 0
}
if ($Phase -eq "log") {
    Select-String -Path (Join-Path $OutDir "import_import_ground_detail_materials.log") -Pattern "LogPython: Error|GROUND DETAIL" |
        Select-Object -Last 15 | ForEach-Object { Write-Host $_.Line }
    Get-ChildItem (Join-Path $ProjectRoot "Content\Art\Materials") -File -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "MAT_UASSET $($_.Name) $($_.Length)" }
    exit 0
}
if ($Phase -eq "captures") {
    Set-Location $ProjectRoot
    $Shots = @(
        @{ Name = "street_close"; Params = @{ NoFog = $true; Loc = "-1200,-800,350"; Rot = "-30,0,0"; Delay = 12.0 } },
        @{ Name = "fog_spawn"; Params = @{ FogView = $true; ResX = 1280; ResY = 720; Delay = 14.0 } },
        @{ Name = "backyard"; Params = @{ NoFog = $true; Loc = "0,1650,600"; Rot = "-30,90,0"; Delay = 12.0 } }
    )
    $Failed = @()
    foreach ($Shot in $Shots) {
        $OutName = "ground_${Tag}_$($Shot.Name).png"
        Write-Host "=== SHOT $OutName ==="
        $ShotParams = $Shot.Params
        & .\Scripts\capture_scene.ps1 -OutName $OutName @ShotParams -TimeoutSeconds 300
        $Code = $LASTEXITCODE
        Copy-Item "Saved\LoopEngineering\capture.log" "Saved\GroundBatch\ground_${Tag}_$($Shot.Name).log" -Force -ErrorAction SilentlyContinue
        Select-String -Path "Saved\GroundBatch\ground_${Tag}_$($Shot.Name).log" -Pattern "WESTERN ground detail|WESTERN fog|GPUCrash" -ErrorAction SilentlyContinue |
            ForEach-Object { Write-Host $_.Line }
        $Png = Join-Path $ProjectRoot "Saved\LoopEngineering\$OutName"
        if ($Code -ne 0 -or -not (Test-Path $Png)) { Write-Host "SHOT FAIL $OutName code=$Code"; $Failed += $OutName }
        else { Write-Host "SHOT OK $OutName $((Get-Item $Png).Length) bytes" }
    }
    if ($Failed.Count -gt 0) { Write-Host "CAPTURES FAILED: $($Failed -join ', ')"; exit 1 }
    Write-Host "CAPTURES OK tag=$Tag"
    exit 0
}
Write-Host "unknown phase $Phase"
exit 2
