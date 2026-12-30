# Import skeletal characters + SFX headless and report markers.
# Run as nightmare-agent in the agent clone.
[CmdletBinding()]
param()
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$EditorCmd = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$UProject = Join-Path $ProjectRoot "Nightmare.uproject"
$OutDir = Join-Path $ProjectRoot "Saved\LoopEngineering"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$Stamp = Get-Date -Format yyyyMMdd_HHmmss
$Failed = $false
foreach ($Script in @("import_skeletal_characters.py", "import_sfx.py")) {
    $LogPath = Join-Path $OutDir ("import_" + [IO.Path]::GetFileNameWithoutExtension($Script) + "_" + $Stamp + ".log")
    $ScriptPath = Join-Path $PSScriptRoot $Script
    Write-Host "IMPORT RUN $Script log=$LogPath"
    $ArgLine = @(
        ('"' + $UProject + '"'),
        "-run=pythonscript",
        ('-script="' + $ScriptPath + '"'),
        "-unattended", "-NullRHI", "-nosound", "-nosplash", "-nop4",
        ('-abslog="' + $LogPath + '"')
    ) -join ' '
    $Proc = Start-Process -FilePath $EditorCmd -ArgumentList $ArgLine -Wait -PassThru -NoNewWindow
    Write-Host "IMPORT EXIT $Script code=$($Proc.ExitCode)"
    if (Test-Path $LogPath) {
        Select-String -Path $LogPath -Pattern "IMPORTED|ANIMPROBE.*survivor|SKELETAL_IMPORT_DONE|SFX_IMPORT|SFX_ONESHOT_FAIL|LogPython: Error|Traceback" |
            ForEach-Object { Write-Host $_.Line }
        $Done = Select-String -Path $LogPath -Pattern "SKELETAL_IMPORT_DONE|SFX_IMPORT_DONE" -Quiet
        if (-not $Done) { $Failed = $true }
    } else {
        Write-Host "IMPORT NO LOG $Script"
        $Failed = $true
    }
}
if ($Failed) { exit 1 }
Write-Host "IMPORTS OK"
exit 0
