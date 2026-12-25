whoami
$Root='D:\DDD\agent\nightmare'; Set-Location $Root
. (Join-Path $Root 'Scripts\Resolve-UeEnv.ps1')
$Cmd=Join-Path (Resolve-UeEnv).UE_ROOT 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$log=Join-Path $Root 'Saved\LoopEngineering\music_import.log'
$argLine=@('"'+(Join-Path $Root 'Nightmare.uproject')+'"','-run=pythonscript',('-script="'+(Join-Path $Root 'Scripts\import_music.py')+'"'),'-unattended','-NullRHI','-nosound','-nosplash','-nop4',('-abslog="'+$log+'"')) -join ' '
$p=Start-Process -FilePath $Cmd -ArgumentList $argLine -Wait -PassThru -NoNewWindow
Write-Host "MUSIC IMPORT EXIT=$($p.ExitCode)"
Select-String -Path $log -Pattern 'MUSIC_IMPORT|MUSIC_LOOP|LogPython: Error|Traceback' | ForEach-Object { Write-Host $_.Line }
