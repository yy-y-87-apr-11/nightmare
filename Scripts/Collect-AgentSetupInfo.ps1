#Requires -Version 5.1
<#
.SYNOPSIS
  Read-only inventory for setting up the limited Windows UE agent account.

.DESCRIPTION
  Collects only what step 0 of docs/WINDOWS_AGENT_ACCOUNT.md needs:
  Windows/hardware basics, local users, sshd/Tailscale service state,
  Git/Git LFS, Visual Studio instances, Windows SDK, Unreal Engine
  installs, and (optionally) the Nightmare project path/branch state.

  It changes nothing, needs no administrator rights, and never reads
  passwords, tokens, browser data, or files outside the paths above.
  From ue.local.env it reads only the UE_ROOT line.
  Review the output before pasting it anywhere.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\Collect-AgentSetupInfo.ps1 -Copy

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\Collect-AgentSetupInfo.ps1 -ProjectPath "D:\DDD\nightmare" -Copy
#>
[CmdletBinding()]
param(
    [string]$ProjectPath = '',
    [switch]$Copy
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Continue'

$lines = New-Object System.Collections.Generic.List[string]

function Add-Line {
    param([string]$Text = '')
    $lines.Add($Text)
}

function Add-Section {
    param([string]$Title)
    Add-Line ''
    Add-Line "== $Title =="
}

function Get-Prop {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $prop = $Object.PSObject.Properties[$Name]
    if ($null -eq $prop) { return $null }
    return $prop.Value
}

function Format-GB {
    param([double]$Bytes)
    return ('{0:N1} GB' -f ($Bytes / 1GB))
}

Add-Line 'Nightmare agent setup - step 0 inventory (read-only)'
Add-Line ('Generated: ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
Add-Line ('PowerShell: ' + $PSVersionTable.PSVersion.ToString())

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
$isAdmin = $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
Add-Line ('Running as administrator: ' + $isAdmin)

Add-Section 'Windows and hardware'
try {
    $os = Get-CimInstance Win32_OperatingSystem -ErrorAction Stop
    Add-Line ('OS: ' + $os.Caption + ' ' + $os.Version + ' build ' + $os.BuildNumber)
} catch {
    Add-Line ('OS: could not read (' + $_.Exception.Message + ')')
}
try {
    $cs = Get-CimInstance Win32_ComputerSystem -ErrorAction Stop
    Add-Line ('RAM: ' + (Format-GB ([double]$cs.TotalPhysicalMemory)))
} catch { }
try {
    foreach ($cpu in @(Get-CimInstance Win32_Processor -ErrorAction Stop)) {
        Add-Line ('CPU: ' + $cpu.Name.Trim() + ' (' + $cpu.NumberOfCores + ' cores / ' + $cpu.NumberOfLogicalProcessors + ' threads)')
    }
} catch { }
try {
    foreach ($gpu in @(Get-CimInstance Win32_VideoController -ErrorAction Stop)) {
        Add-Line ('GPU: ' + $gpu.Name)
    }
} catch { }
try {
    foreach ($disk in @(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3' -ErrorAction Stop)) {
        Add-Line ('Drive ' + $disk.DeviceID + ' free ' + (Format-GB ([double]$disk.FreeSpace)) + ' of ' + (Format-GB ([double]$disk.Size)))
    }
} catch { }

Add-Section 'Local users'
try {
    foreach ($user in @(Get-LocalUser -ErrorAction Stop)) {
        Add-Line ('User: ' + $user.Name + ' enabled=' + $user.Enabled)
    }
} catch {
    Add-Line ('Local users: could not read (' + $_.Exception.Message + ')')
}
try {
    # Well-known SID, not the name 'Administrators': built-in group names
    # are localized (e.g. zh-TW Windows), SIDs are not.
    $admins = @(Get-LocalGroupMember -SID 'S-1-5-32-544' -ErrorAction Stop | ForEach-Object { $_.Name })
    Add-Line ('Administrators members: ' + ($admins -join ', '))
} catch {
    Add-Line ('Administrators members: could not read (' + $_.Exception.Message + ')')
}

Add-Section 'Services'
foreach ($serviceName in @('sshd', 'Tailscale')) {
    $service = Get-Service -Name $serviceName -ErrorAction SilentlyContinue
    if ($null -eq $service) {
        Add-Line ($serviceName + ': not installed / not found')
    } else {
        Add-Line ($serviceName + ': status=' + $service.Status + ' startType=' + $service.StartType)
    }
}
$tailscaleExe = Join-Path $env:ProgramFiles 'Tailscale\tailscale.exe'
if (Test-Path -LiteralPath $tailscaleExe) {
    $tsVersion = & $tailscaleExe version 2>$null | Select-Object -First 1
    Add-Line ('Tailscale version: ' + $tsVersion)
} else {
    Add-Line 'Tailscale version: exe not found in Program Files'
}

Add-Section 'Git'
foreach ($tool in @('git', 'git-lfs')) {
    $cmd = Get-Command $tool -ErrorAction SilentlyContinue
    if ($null -eq $cmd) {
        Add-Line ($tool + ': not on PATH')
    } else {
        $version = & $cmd.Source --version 2>$null | Select-Object -First 1
        Add-Line ($tool + ': ' + $version + ' (' + $cmd.Source + ')')
    }
}

Add-Section 'Visual Studio / Build Tools'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    Add-Line 'vswhere.exe: not found (no Visual Studio Installer detected)'
} else {
    try {
        $instances = @((& $vswhere -all -products '*' -format json 2>$null | Out-String) | ConvertFrom-Json)
        if ($instances.Count -eq 0) {
            Add-Line 'VS instances: none reported by vswhere'
        }
        foreach ($instance in $instances) {
            Add-Line ('VS: ' + (Get-Prop $instance 'displayName') + ' ' + (Get-Prop $instance 'installationVersion') +
                ' complete=' + (Get-Prop $instance 'isComplete') + ' path=' + (Get-Prop $instance 'installationPath'))
        }
    } catch {
        Add-Line ('VS instances: could not parse vswhere output (' + $_.Exception.Message + ')')
    }
    $vcPaths = @(& $vswhere -all -products '*' -requires 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' -property installationPath 2>$null)
    if ($vcPaths.Count -eq 0) {
        Add-Line 'MSVC x86/x64 tools component: not found in any instance'
    } else {
        foreach ($vcPath in $vcPaths) {
            Add-Line ('MSVC x86/x64 tools component: present in ' + $vcPath)
        }
    }
}
try {
    $sdkRoot = Get-ItemPropertyValue -Path 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' -Name 'KitsRoot10' -ErrorAction Stop
    Add-Line ('Windows SDK root: ' + $sdkRoot)
    $sdkInclude = Join-Path $sdkRoot 'Include'
    if (Test-Path -LiteralPath $sdkInclude) {
        $sdkVersions = @(Get-ChildItem -LiteralPath $sdkInclude -Directory -ErrorAction SilentlyContinue | ForEach-Object { $_.Name })
        Add-Line ('Windows SDK versions: ' + ($sdkVersions -join ', '))
    }
} catch {
    Add-Line 'Windows SDK: KitsRoot10 registry value not found'
}

Add-Section 'Unreal Engine installs'
$uePaths = @{}
function Add-UeCandidate {
    param([string]$Label, [string]$Path)
    if ([string]::IsNullOrWhiteSpace($Path)) { return }
    $trimmed = $Path.Trim().TrimEnd('\')
    if (-not $uePaths.ContainsKey($trimmed.ToLowerInvariant())) {
        $uePaths[$trimmed.ToLowerInvariant()] = $trimmed
    }
    Add-Line ('UE candidate [' + $Label + ']: ' + $trimmed)
}

if (-not [string]::IsNullOrWhiteSpace($env:UE_ROOT)) {
    Add-UeCandidate 'env UE_ROOT' $env:UE_ROOT
}

$launcherDat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
if (Test-Path -LiteralPath $launcherDat) {
    try {
        $launcher = Get-Content -LiteralPath $launcherDat -Raw -Encoding UTF8 | ConvertFrom-Json
        foreach ($entry in @(Get-Prop $launcher 'InstallationList')) {
            $appName = [string](Get-Prop $entry 'AppName')
            if ($appName -like 'UE_*') {
                Add-UeCandidate ('Launcher ' + $appName + ' ' + (Get-Prop $entry 'AppVersion')) ([string](Get-Prop $entry 'InstallLocation'))
            }
        }
    } catch {
        Add-Line ('LauncherInstalled.dat: could not parse (' + $_.Exception.Message + ')')
    }
} else {
    Add-Line 'LauncherInstalled.dat: not found'
}

$ueRegRoot = 'HKLM:\SOFTWARE\EpicGames\Unreal Engine'
if (Test-Path -LiteralPath $ueRegRoot) {
    foreach ($subKey in @(Get-ChildItem -LiteralPath $ueRegRoot -ErrorAction SilentlyContinue)) {
        $installedDir = Get-ItemPropertyValue -Path $subKey.PSPath -Name 'InstalledDirectory' -ErrorAction SilentlyContinue
        if (-not [string]::IsNullOrWhiteSpace([string]$installedDir)) {
            Add-UeCandidate ('registry ' + $subKey.PSChildName) ([string]$installedDir)
        }
    }
}

$ueBuildsKey = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
if (Test-Path -LiteralPath $ueBuildsKey) {
    $builds = Get-ItemProperty -Path $ueBuildsKey -ErrorAction SilentlyContinue
    if ($null -ne $builds) {
        foreach ($prop in $builds.PSObject.Properties) {
            if ($prop.Name -notlike 'PS*') {
                Add-UeCandidate ('custom build ' + $prop.Name) ([string]$prop.Value)
            }
        }
    }
}

if ($uePaths.Count -eq 0) {
    Add-Line 'UE installs: none auto-detected; please report the UE 5.8 root manually'
} else {
    foreach ($uePath in @($uePaths.Values | Sort-Object)) {
        $editorCmd = Join-Path $uePath 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $buildBat = Join-Path $uePath 'Engine\Build\BatchFiles\Build.bat'
        Add-Line ('UE check: ' + $uePath +
            ' exists=' + (Test-Path -LiteralPath $uePath) +
            ' UnrealEditor-Cmd=' + (Test-Path -LiteralPath $editorCmd) +
            ' Build.bat=' + (Test-Path -LiteralPath $buildBat))
    }
}

Add-Section 'Nightmare project'
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    $scriptParent = Split-Path -Parent $PSScriptRoot
    if (Test-Path -LiteralPath (Join-Path $scriptParent 'Nightmare.uproject')) {
        $ProjectPath = $scriptParent
        Add-Line 'Project path: auto-detected from script location'
    }
}
if ([string]::IsNullOrWhiteSpace($ProjectPath)) {
    Add-Line 'Project path: not supplied (re-run with -ProjectPath "<path to nightmare>")'
} else {
    Add-Line ('Project path: ' + $ProjectPath)
    Add-Line ('Project path exists: ' + (Test-Path -LiteralPath $ProjectPath))
    $uproject = Join-Path $ProjectPath 'Nightmare.uproject'
    Add-Line ('Nightmare.uproject exists: ' + (Test-Path -LiteralPath $uproject))
    if (Test-Path -LiteralPath $uproject) {
        try {
            $projectJson = Get-Content -LiteralPath $uproject -Raw -Encoding UTF8 | ConvertFrom-Json
            Add-Line ('EngineAssociation: ' + (Get-Prop $projectJson 'EngineAssociation'))
        } catch {
            Add-Line ('EngineAssociation: could not parse .uproject (' + $_.Exception.Message + ')')
        }
    }
    $envFile = Join-Path $ProjectPath 'ue.local.env'
    if (Test-Path -LiteralPath $envFile) {
        $ueRootLine = Get-Content -LiteralPath $envFile -Encoding UTF8 |
            Where-Object { $_ -match '^\s*UE_ROOT\s*=' } |
            Select-Object -First 1
        if ([string]::IsNullOrWhiteSpace([string]$ueRootLine)) {
            Add-Line 'ue.local.env: exists, no UE_ROOT line'
        } else {
            Add-Line ('ue.local.env: ' + $ueRootLine.Trim())
        }
    } else {
        Add-Line 'ue.local.env: not present'
    }
    $gitCmd = Get-Command git -ErrorAction SilentlyContinue
    if (($null -ne $gitCmd) -and (Test-Path -LiteralPath (Join-Path $ProjectPath '.git'))) {
        $branch = & $gitCmd.Source -C $ProjectPath rev-parse --abbrev-ref HEAD 2>$null | Select-Object -First 1
        $dirtyCount = @(& $gitCmd.Source -C $ProjectPath status --porcelain 2>$null).Count
        Add-Line ('Git branch: ' + $branch + ' dirtyEntries=' + $dirtyCount)
    }
}

Add-Line ''
Add-Line 'End of inventory. Review before pasting; no passwords or tokens were collected.'

$report = $lines -join "`r`n"
Write-Output $report
if ($Copy) {
    try {
        Set-Clipboard -Value $report
        Write-Host ''
        Write-Host 'Report copied to clipboard.'
    } catch {
        Write-Host ''
        Write-Host ('Could not copy to clipboard: ' + $_.Exception.Message)
    }
}
