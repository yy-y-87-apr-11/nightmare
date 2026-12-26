# PERFCAP A/B at a fixed resolution: preset high vs low plus
# single-knob variants (volumetric fog off / Lumen off / shadows off)
# to split where the frame time goes. Runs as nightmare-agent over SSH.
# Each variant: -game -RenderOffScreen, NIGHTMARE_CAPTURE_PERF=1
# (warmup, 6s spawn phase, 6s backyard phase, PERFCAP log lines).
[CmdletBinding()]
param(
    [int]$ResX = 1920,
    [int]$ResY = 1080,
    [double]$Delay = 8.0,
    [int]$TimeoutSeconds = 300,
    [string[]]$Variants = @("high", "low", "nofog", "nolumen", "noshadow")
)
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$EditorExe = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$UProject = Join-Path $ProjectRoot "Nightmare.uproject"
$OutDir = Join-Path $ProjectRoot "Saved\LoopEngineering"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$VariantArgs = @{
    "high"     = @("-NightmarePerf=high")
    "low"      = @("-NightmarePerf=low")
    "nofog"    = @("-NightmarePerf=high", "-ExecCmds=r.VolumetricFog 0")
    "nolumen"  = @("-NightmarePerf=high", "-ExecCmds=r.Lumen.DiffuseIndirect.Allow 0, r.Lumen.Reflections.Allow 0")
    "noshadow" = @("-NightmarePerf=high", "-ExecCmds=sg.ShadowQuality 0")
}

foreach ($Variant in $Variants) {
    if (-not $VariantArgs.ContainsKey($Variant)) {
        Write-Host "PERFAB unknown variant $Variant (skipped)"
        continue
    }
    $LogPath = Join-Path $OutDir "perfab_${Variant}_${ResX}x${ResY}.log"
    $ShotPath = Join-Path $OutDir "perfab_${Variant}_${ResX}x${ResY}.png"
    $env:NIGHTMARE_CAPTURE_PERF = "1"
    $env:NIGHTMARE_CAPTURE_DELAY = "$Delay"
    $env:NIGHTMARE_CAPTURE_PATH = $ShotPath
    $env:NIGHTMARE_CAPTURE_LOC = "0,-950,190"
    $env:NIGHTMARE_CAPTURE_ROT = "-4,90,0"
    $Args = @(
        "`"$UProject`"",
        "-game",
        "-RenderOffScreen",
        "-unattended", "-nosound", "-nosplash", "-nop4",
        "-NightmareCapture",
        "-ResX=$ResX", "-ResY=$ResY", "-windowed",
        "-abslog=`"$LogPath`""
    ) + $VariantArgs[$Variant]
    Write-Host "PERFAB variant=$Variant res=${ResX}x${ResY} launching"
    $Proc = Start-Process -FilePath $EditorExe -ArgumentList $Args -PassThru
    if (-not $Proc.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
        Write-Host "PERFAB variant=$Variant TIMEOUT"
        continue
    }
    if (Test-Path $LogPath) {
        Select-String -Path $LogPath -Pattern "PERFCAP|PERFPRESET|LOADINGGATE" |
            ForEach-Object { Write-Host "PERFAB[$Variant] $($_.Line)" }
    } else {
        Write-Host "PERFAB variant=$Variant NO LOG"
    }
}
Write-Host "PERFAB DONE"
