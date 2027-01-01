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
    [string[]]$Variants = @("high", "low", "nofog", "nolumen", "noshadow"),
    # >0: jump round clock + fill enemy/pickup caps (late phase).
    [double]$PerfElapsed = 0,
    # >0: r.ScreenPercentage applied by capture after the preset
    # (116 on the 888x500 offscreen cap ~= fullscreen 1030x579).
    [double]$ScreenPct = 0,
    # Moving-camera sample (VSM/fog-history invalidation).
    [switch]$PerfPan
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
    # 2026-12-26 late phase still GPU 26-36ms on Low: split the
    # remaining passes against the Low baseline, one knob at a time.
    "lownofog"    = @("-NightmarePerf=low", "-ExecCmds=r.VolumetricFog 0")
    "lownoshadow" = @("-NightmarePerf=low", "-ExecCmds=sg.ShadowQuality 0")
    "lownolumen"  = @("-NightmarePerf=low", "-ExecCmds=r.DynamicGlobalIlluminationMethod 0, r.ReflectionMethod 0")
    "lowfxaa"     = @("-NightmarePerf=low", "-ExecCmds=r.AntiAliasingMethod 1")
    "lownopost"   = @("-NightmarePerf=low", "-ExecCmds=r.PostProcessing.DisableMaterials 1")
    "lowalloff"   = @("-NightmarePerf=low", "-ExecCmds=r.VolumetricFog 0, sg.ShadowQuality 0, r.DynamicGlobalIlluminationMethod 0, r.ReflectionMethod 0, r.AntiAliasingMethod 1, r.PostProcessing.DisableMaterials 1")
    "low50"  = @("-NightmarePerf=low", "-ExecCmds=r.ScreenPercentage 50")
    "low100" = @("-NightmarePerf=low", "-ExecCmds=r.ScreenPercentage 100")
    # 2026-12-26 fullscreen-equivalent: RenderOffScreen caps the
    # viewport at 888x500, so Low 67% renders 595x335 while the
    # user's fullscreen Low renders 1030x579 (~3x pixels, Frame
    # ~30ms vs proxy ~14ms). ScreenPercentage 116 on the capped
    # viewport renders ~1030x580 -- same pixel count as fullscreen,
    # so single-knob deltas at 116 split the fullscreen GPU cost.
    # Run these with -ScreenPct 116 (ExecCmds would be overwritten
    # by the preset; capture applies the env value after it).
    "low116"         = @("-NightmarePerf=low")
    "low116nofog"    = @("-NightmarePerf=low", "-ExecCmds=r.VolumetricFog 0")
    "low116noshadow" = @("-NightmarePerf=low", "-ExecCmds=sg.ShadowQuality 0")
    "low116nopost"   = @("-NightmarePerf=low", "-ExecCmds=r.PostProcessing.DisableMaterials 1, r.BloomQuality 0")
    "low116notrans"  = @("-NightmarePerf=low", "-ExecCmds=ShowFlag.Translucency 0")
    "low116alloff"   = @("-NightmarePerf=low", "-ExecCmds=r.VolumetricFog 0, sg.ShadowQuality 0, r.PostProcessing.DisableMaterials 1, r.BloomQuality 0, ShowFlag.Translucency 0")
    # 2027-01-01 settlement downscale A/B (run with -PerfElapsed 292
    # -ScreenPct 116): real settlement popup over the late world.
    # settlementoff = panel shown, downscale disabled (baseline,
    # uncapped); settlementuncap = downscale on, MaxFPS re-uncapped
    # (raw frame cost); settlement = downscale on as shipped
    # (t.MaxFPS 30 pacing, avgMs floors at ~33.3 by design).
    "settlementoff"   = @("-NightmarePerf=low")
    "settlementuncap" = @("-NightmarePerf=low")
    "settlement"      = @("-NightmarePerf=low")
}

foreach ($Variant in $Variants) {
    if (-not $VariantArgs.ContainsKey($Variant)) {
        Write-Host "PERFAB unknown variant $Variant (skipped)"
        continue
    }
    $LogPath = Join-Path $OutDir "perfab_${Variant}_${ResX}x${ResY}.log"
    $ShotPath = Join-Path $OutDir "perfab_${Variant}_${ResX}x${ResY}.png"
    $env:NIGHTMARE_CAPTURE_PERF = "1"
    $env:NIGHTMARE_CAPTURE_PERF_ELAPSED = "$PerfElapsed"
    $env:NIGHTMARE_CAPTURE_SCREEN_PCT = "$ScreenPct"
    $env:NIGHTMARE_CAPTURE_PERF_PAN = if ($PerfPan) { "1" } else { "0" }
    $env:NIGHTMARE_CAPTURE_PERF_SETTLEMENT = if ($Variant -like "settlement*") { "1" } else { "0" }
    $env:NIGHTMARE_DISABLE_SETTLEMENT_DOWNSCALE = if ($Variant -eq "settlementoff") { "1" } else { "0" }
    $env:NIGHTMARE_CAPTURE_PERF_SETTLEMENT_UNCAP = if ($Variant -eq "settlementuncap") { "1" } else { "0" }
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
        Select-String -Path $LogPath -Pattern "PERFCAP|PERFPRESET|LOADINGGATE|SETTLEMENTPERF" |
            ForEach-Object { Write-Host "PERFAB[$Variant] $($_.Line)" }
    } else {
        Write-Host "PERFAB variant=$Variant NO LOG"
    }
}
Write-Host "PERFAB DONE"
