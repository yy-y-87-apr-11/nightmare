whoami
Set-Location 'D:\DDD\agent\nightmare'
if (Get-Process UnrealEditor -ErrorAction SilentlyContinue) { Write-Host 'EDITOR_OPEN_STOP'; exit 2 }
& .\Scripts\build_and_test.ps1 -SkipTests *>&1 | Tee-Object Saved\LoopEngineering\grip_clean_build.log | Select-Object -Last 5
Write-Host "BUILD_EXIT=$LASTEXITCODE"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$env:NIGHTMARE_CAPTURE_ADSSEQ = "1"
foreach ($d in 'F','L','R','B','J') {
  $env:NIGHTMARE_CAPTURE_ADSDIR = $d
  & .\Scripts\capture_scene.ps1 -OutName "grip_clean_$d.png" -PlayerView -NoFog -Loc "0,-1400,190" -Rot "-12,90,0" -Delay 10 -TimeoutSeconds 300 | Select-Object -Last 3
  Write-Host "CAP_$d=$LASTEXITCODE"
  Select-String -Path Saved\LoopEngineering\capture.log -Pattern 'ADSCAP|GRIP clean' | Select-Object -Last 14 | ForEach-Object { Write-Host $_.Line }
}
Remove-Item Env:NIGHTMARE_CAPTURE_ADSSEQ -ErrorAction SilentlyContinue
Remove-Item Env:NIGHTMARE_CAPTURE_ADSDIR -ErrorAction SilentlyContinue
