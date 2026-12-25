whoami
Set-Location 'D:\DDD\agent\nightmare'
if (Get-Process UnrealEditor -ErrorAction SilentlyContinue) { Write-Host 'EDITOR_OPEN_STOP'; exit 2 }
& .\Scripts\build_and_test.ps1 -SkipTests *>&1 | Tee-Object Saved\LoopEngineering\gun_place_build.log | Select-Object -Last 5
Write-Host "BUILD_EXIT=$LASTEXITCODE"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& .\Scripts\capture_scene.ps1 -OutName gun_place_topdown.png -WeaponPose -NoFog -Loc "-575,-705,445" -Rot "-50,-43,0" -TimeoutSeconds 300 | Select-Object -Last 3
Write-Host "CAP_TOP=$LASTEXITCODE"
Select-String -Path Saved\LoopEngineering\capture.log -Pattern 'GRIP clean|WEAPON attached' | Select-Object -Last 4 | ForEach-Object { Write-Host $_.Line }
& .\Scripts\capture_scene.ps1 -OutName gun_place_side.png -WeaponPose -NoFog -Loc "-380,-1090,270" -Rot "-5,90,0" -TimeoutSeconds 300 | Select-Object -Last 3
Write-Host "CAP_SIDE=$LASTEXITCODE"
& .\Scripts\capture_scene.ps1 -OutName gun_place_player.png -PlayerView -NoFog -Loc "0,-1400,190" -Rot "-12,90,0" -Delay 8 -TimeoutSeconds 300 | Select-Object -Last 3
Write-Host "CAP_PLAYER=$LASTEXITCODE"
Write-Host 'GUN PLACE DONE'
