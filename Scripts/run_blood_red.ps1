# PIE 2026-12-25: wall blood findability + perceptible shallow red.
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
  $log = Join-Path $LogDir 'blood_red_materials.log'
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
    Tee-Object (Join-Path $LogDir 'blood_red_build_tests.log')
  Write-Host "BUILD_TESTS EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'acceptance') {
  & (Join-Path $Root 'Scripts\run_acceptance.ps1') -TimeoutSeconds 300 *>&1 |
    Tee-Object (Join-Path $LogDir 'blood_red_acceptance.log')
  Write-Host "ACCEPTANCE EXIT=$LASTEXITCODE"
}
elseif ($phase -eq 'fogonly') {
  $env:NIGHTMARE_FOG_VARIANT = 'gameplay240'
  & .\Scripts\capture_scene.ps1 -OutName 'blood_red_after_fog_late.png' -PlayerView -Loc '0,-1200,190' -Rot '-4,90,0' -ResX 960 -ResY 540 -Delay 14.0 -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE fog"
  Copy-Item 'Saved\LoopEngineering\capture.log' 'Saved\LoopEngineering\blood_red_after_fog_late.log' -Force -ErrorAction SilentlyContinue
  Select-String -Path 'Saved\LoopEngineering\blood_red_after_fog_late.log' -Pattern 'FOGCAP|ROUND|GPUCrash' -ErrorAction SilentlyContinue | Select -Last 10 | ForEach-Object { Write-Host $_.Line }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
}
elseif ($phase -eq 'captures') {
  $tag = $args[1]
  $shots = @(
    @{ Name="hotel_blood"; Env=""; Loc="-1100,-680,190"; Rot="-3,90,0" },
    @{ Name="common_blood"; Env=""; Loc="1350,-320,190"; Rot="-3,90,0" },
    @{ Name="fog_late"; Env="gameplay240"; Loc="0,-1200,190"; Rot="-4,90,0" }
  )
  foreach ($s in $shots) {
    $out = "blood_red_${tag}_$($s.Name).png"
    Write-Host "=== SHOT $out env=$($s.Env) ==="
    if ($s.Env) { $env:NIGHTMARE_FOG_VARIANT = $s.Env } else { Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue }
    & .\Scripts\capture_scene.ps1 -OutName $out -PlayerView -Loc $s.Loc -Rot $s.Rot -ResX 1280 -ResY 720 -Delay 14.0 -TimeoutSeconds 300
    Write-Host "SHOT EXIT=$LASTEXITCODE $out"
    Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\blood_red_${tag}_$($s.Name).log" -Force -ErrorAction SilentlyContinue
    Select-String -Path "Saved\LoopEngineering\blood_red_${tag}_$($s.Name).log" -Pattern 'FOGVARIANT|FOGCAP|wall blood|GPUCrash|Video memory|Failed to compile|shader.*error' -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_.Line }
  }
  Remove-Item Env:NIGHTMARE_FOG_VARIANT -ErrorAction SilentlyContinue
  $out = "blood_red_${tag}_gun_idle_walk_aim.png"
  Write-Host "=== SHOT $out weaponpose ==="
  & .\Scripts\capture_scene.ps1 -OutName $out -WeaponPose -NoFog -Loc "-280,-1400,300" -Rot "-6,90,0" -TimeoutSeconds 300
  Write-Host "SHOT EXIT=$LASTEXITCODE $out"
  Copy-Item 'Saved\LoopEngineering\capture.log' "Saved\LoopEngineering\blood_red_${tag}_gun.log" -Force -ErrorAction SilentlyContinue
  Select-String -Path "Saved\LoopEngineering\blood_red_${tag}_gun.log" -Pattern 'WEAPON attached|GPUCrash|Failed to compile' -ErrorAction SilentlyContinue |
    ForEach-Object { Write-Host $_.Line }
}
Write-Host 'BLOOD RED DONE'
