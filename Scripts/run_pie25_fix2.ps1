# PIE 2026-12-25 fix2: wall blood/gun/backyard + fog A-D comparison.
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
  $log = Join-Path $LogDir 'pie25_fix2_materials.log'
  $argLine = @('"' + (Join-Path $Root 'Nightmare.uproject') + '"', '-run=pythonscript',
    ('-script="' + (Join-Path $Root 'Scripts\import_fablibrary_decals.py') + '"'),
    '-unattended','-NullRHI','-nosound','-nosplash','-nop4', ('-abslog="' + $log + '"')) -join ' '
  $p = Start-Process -FilePath $Cmd -ArgumentList $argLine -Wait -PassThru -NoNewWindow
  Write-Host "MATERIALS EXIT=$($p.ExitCode)"
  Select-String -Path $log -Pattern 'FABDECAL|LogPython: Error|Traceback|Failed to compile|shader.*error' |
    ForEach-Object { Write-Host $_.Line }
}
elseif ($phase -eq 'build') {
  & (Join-Path $Root 'Scripts\build_and_test.ps1') -RunTests *>&1 |
    Tee-Object (Join-Path $LogDir 'pie25_fix2_build_tests.log')
  Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 300 *>&1 |
    Tee-Object (Join-Path $LogDir 'pie25_fix2_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'captures') {
  $tag = $args[1]
  $shots = @(
    @{ Name="wall_hotel_close"; Env=""; Params=@{ NoFog=$true; Loc="-1100,-560,300"; Rot="-6,90,0"; Delay=12.0 } },
    @{ Name="wall_common_close"; Env=""; Params=@{ NoFog=$true; Loc="1150,-220,300"; Rot="-6,90,0"; Delay=12.0 } },
    @{ Name="backyard_garden"; Env=""; Params=@{ NoFog=$true; Loc="1150,1380,720"; Rot="-38,90,0"; Delay=12.0 } },
    @{ Name="gun_idle_walk_aim"; Env=""; Params=@{ WeaponPose=$true; NoFog=$true; Loc="-280,-1400,300"; Rot="-6,90,0"; Delay=10.0 } },
    @{ Name="fogA_start250_nored"; Env="fogA"; Params=@{ PlayerView=$true; Loc="0,-700,190"; Rot="-4,90,0"; ResX=1280; ResY=720; Delay=14.0 } },
    @{ Name="fogB_start200_nored"; Env="fogB"; Params=@{ PlayerView=$true; Loc="0,-700,190"; Rot="-4,90,0"; ResX=1280; ResY=720; Delay=14.0 } },
    @{ Name="fogC_start200_red"; Env="fogC"; Params=@{ PlayerView=$true; Loc="0,-700,190"; Rot="-4,90,0"; ResX=1280; ResY=720; Delay=14.0 } },
    @{ Name="fogD_start225_red"; Env="fogD"; Params=@{ PlayerView=$true; Loc="0,-700,190"; Rot="-4,90,0"; ResX=1280; ResY=720; Delay=14.0 } }
  )
  foreach ($s in $shots) {
    $out = "pie25_fix2_${tag}_$($s.Name).png"
    Write-Host "=== SHOT $out env=$($s.Env) ==="
    if ($s.Env) { $env:NIGHTMARE_FOG_VARIANT = $s.Env } else { Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue }
    $sp = $s.Params
    & .\Scripts\capture_scene.ps1 -OutName $out @sp -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\pie25_fix2_${tag}_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\pie25_fix2_${tag}_$($s.Name).log" -Pattern 'FOGVARIANT|wall blood|WEAPON attached|GPUCrash|Video memory|Failed to compile|shader.*error' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
}
Write-Host 'PIE25 FIX2 DONE'
