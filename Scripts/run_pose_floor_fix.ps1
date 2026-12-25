# Pose + western floor fix: materials, build/tests/acceptance, captures.
whoami
$ErrorActionPreference = 'Continue'
$Root = 'D:\DDD\agent\nightmare'
Set-Location $Root
. (Join-Path $Root 'Scripts\Resolve-UeEnv.ps1')
$UeRoot = (Resolve-UeEnv).UE_ROOT
$Cmd = Join-Path $UeRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$LogDir = Join-Path $Root 'Saved\LoopEngineering'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$phase = $args[0]
if ($phase -eq 'materials') {
  $log = Join-Path $LogDir 'western_ground_materials.log'
  $argLine = @('"' + (Join-Path $Root 'Nightmare.uproject') + '"', '-run=pythonscript',
    ('-script="' + (Join-Path $Root 'Scripts\make_western_ground_materials.py') + '"'),
    '-unattended','-NullRHI','-nosound','-nosplash','-nop4', ('-abslog="' + $log + '"')) -join ' '
  $p = Start-Process -FilePath $Cmd -ArgumentList $argLine -Wait -PassThru -NoNewWindow
  Write-Host "MATERIALS EXIT=$($p.ExitCode)"
  Select-String -Path $log -Pattern 'WESTERN GROUND|LogPython: Error|Traceback|Failed to compile|shader.*error' |
    ForEach-Object { Write-Host $_.Line }
  Get-ChildItem (Join-Path $Root 'Content\Art\Materials\WesternLocal') -ErrorAction SilentlyContinue |
    ForEach-Object { Write-Host "MAT $($_.Name) $($_.Length)" }
  git check-ignore Content/Art/Materials/WesternLocal
}
elseif ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
    Tee-Object (Join-Path $LogDir 'pose_floor_build_tests.log')
  Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 300 *>&1 |
    Tee-Object (Join-Path $LogDir 'pose_floor_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $tag = $args[1]
  $shots = @(
    @{ Name="pose_idle_close"; Params=@{ Gasp=2; NoFog=$true; Loc="-780,-1250,300"; Rot="-8,90,0"; Delay=10.0 } },
    @{ Name="pose_walk_close"; Params=@{ Gasp=2; NoFog=$true; Loc="260,-1250,300"; Rot="-8,90,0"; Delay=10.0 } },
    @{ Name="floor_bright_close"; Params=@{ NoFog=$true; Loc="-900,-500,420"; Rot="-38,35,0"; Delay=12.0 } },
    @{ Name="floor_player_fog"; Params=@{ PlayerView=$true; ResX=1280; ResY=720; Delay=14.0 } },
    @{ Name="menu"; Params=@{ Menu=$true; ResX=1280; ResY=720; Delay=8.0 } },
    @{ Name="perf"; Params=@{ Perf=$true; ResX=1280; ResY=720; Delay=8.0 } },
    @{ Name="spawn_fog"; Params=@{ FogView=$true; ResX=1280; ResY=720; Delay=14.0 } }
  )
  foreach ($s in $shots) {
    $out = "pose_floor_${tag}_$($s.Name).png"
    Write-Host "=== SHOT $out ==="
    $sp = $s.Params
    & .\Scripts\capture_scene.ps1 -OutName $out @sp -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\pose_floor_${tag}_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\pose_floor_${tag}_$($s.Name).log" -Pattern 'SPAWNPOSE|GASPCAP|WESTERN ground materials|GPUCrash|Video memory|out of memory|D3D12' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
}
Write-Host 'POSE FLOOR FIX DONE'
