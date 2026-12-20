<#
.SYNOPSIS
  Harden Windows OpenSSH Server for the nightmare-agent remote UE node.

.DESCRIPTION
  Run in an elevated PowerShell on the user's PC, after OpenSSH Server is
  installed either as the Windows Feature on Demand
  (C:\Windows\System32\OpenSSH) or from the official Win32-OpenSSH MSI
  (C:\Program Files\OpenSSH). This script:
    1. Stops sshd if it is running (no window with default settings).
    2. Backs up sshd_config, removes the default "Match Group administrators"
       block, and enforces: public-key only, no password auth,
       AllowUsers nightmare-agent.
    3. Installs the assistant's public key into
       C:\Users\nightmare-agent\.ssh\authorized_keys with strict ACLs.
    4. Restricts the OpenSSH firewall rule so TCP 22 only accepts
       connections from the assistant's Tailscale IP.
    5. Generates SSH host keys if none exist yet (fresh installs have
       none until first service start), locks their ACLs, validates
       the config with sshd -t, then sets sshd to Automatic and
       starts it.

  Revoke access at any time by removing the key from authorized_keys,
  stopping/disabling the sshd service, or removing the muse device
  from the tailnet.
#>
[CmdletBinding()]
param(
    [string]$AgentUser = "nightmare-agent",
    [string]$AllowedRemoteAddress = "100.93.240.65",
    [string]$PublicKey = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOmo1umHUPuv9eXprxS67BzrffpUiNNTWju4z/XJGGIC hatch"
)

$ErrorActionPreference = "Stop"

# Replace a path's ACL with exactly the given accounts (FullControl),
# inheritance off. icacls /grant:r only replaces the listed accounts and
# leaves other ACEs (e.g. the generating user on host keys) in place,
# which makes sshd refuse to start; a fresh ACL does not.
function Set-StrictAcl {
    param(
        [string]$Path,
        [string[]]$Accounts,
        [string]$Owner,
        [switch]$Directory
    )
    $acl = Get-Acl $Path
    $acl.SetAccessRuleProtection($true, $false)
    foreach ($rule in @($acl.Access)) { [void]$acl.RemoveAccessRule($rule) }
    $inherit = if ($Directory) { "ContainerInherit,ObjectInherit" } else { "None" }
    foreach ($account in $Accounts) {
        $rule = New-Object System.Security.AccessControl.FileSystemAccessRule(
            $account, "FullControl", $inherit, "None", "Allow")
        $acl.AddAccessRule($rule)
    }
    if ($Owner) {
        $acl.SetOwner((New-Object System.Security.Principal.NTAccount($Owner)))
    }
    Set-Acl -Path $Path -AclObject $acl
}

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw "Run this script in an elevated (Administrator) PowerShell."
}

# Locate sshd.exe from either install route; the config file lives in
# %ProgramData%\ssh for both.
$sshdCandidates = @(
    "$env:SystemRoot\System32\OpenSSH\sshd.exe",
    "$env:ProgramFiles\OpenSSH\sshd.exe",
    "${env:ProgramFiles(x86)}\OpenSSH\sshd.exe"
)
$sshdExe = $sshdCandidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $sshdExe) {
    throw "OpenSSH Server is not installed yet (no sshd.exe in System32\OpenSSH or Program Files\OpenSSH). Install the OpenSSH.Server capability or the official Win32-OpenSSH MSI (Server component) first, but do not start the service."
}
if (-not (Get-Service sshd -ErrorAction SilentlyContinue)) {
    throw "sshd.exe found at $sshdExe but the sshd service is not registered. Re-run the installer (MSI Server component) so it registers the service, then run this script again."
}
Write-Host "Using sshd at $sshdExe"

$service = Get-Service sshd -ErrorAction SilentlyContinue
if ($service -and $service.Status -eq "Running") {
    Write-Host "Stopping sshd while hardening..."
    Stop-Service sshd -Force
}

# --- sshd_config -----------------------------------------------------------
$sshDir = Join-Path $env:ProgramData "ssh"
$configPath = Join-Path $sshDir "sshd_config"
if (-not (Test-Path $configPath)) {
    New-Item -ItemType Directory -Force -Path $sshDir | Out-Null
    Copy-Item (Join-Path (Split-Path $sshdExe) "sshd_config_default") $configPath
}
$backupPath = "$configPath.bak-$(Get-Date -Format yyyyMMddHHmmss)"
Copy-Item $configPath $backupPath
Write-Host "Backed up sshd_config to $backupPath"

$directives = [ordered]@{
    "PubkeyAuthentication"        = "yes"
    "PasswordAuthentication"      = "no"
    "KbdInteractiveAuthentication" = "no"
    "PermitEmptyPasswords"        = "no"
    "MaxAuthTries"                = "3"
    "AllowUsers"                  = $AgentUser
}

$lines = Get-Content $configPath
$kept = New-Object System.Collections.Generic.List[string]
$inAdminMatch = $false
foreach ($line in $lines) {
    if ($line -match '^\s*Match\s+Group\s+administrators') { $inAdminMatch = $true; continue }
    if ($inAdminMatch) {
        if ($line -match '^\s*Match\s+') { $inAdminMatch = $false } else { continue }
    }
    $skip = $false
    foreach ($key in $directives.Keys) {
        if ($line -match "^\s*$key\s+") { $skip = $true; break }
    }
    if (-not $skip) { $kept.Add($line) }
}
# Insert in the global section, before any remaining Match block, so the
# directives are not scoped to a Match.
$block = New-Object System.Collections.Generic.List[string]
$block.Add("")
$block.Add("# Nightmare agent hardening ($(Get-Date -Format yyyy-MM-dd))")
foreach ($key in $directives.Keys) { $block.Add("$key $($directives[$key])") }
$insertAt = $kept.Count
for ($i = 0; $i -lt $kept.Count; $i++) {
    if ($kept[$i] -match '^\s*Match\s+') { $insertAt = $i; break }
}
$kept.InsertRange($insertAt, $block)
Set-Content -Path $configPath -Value $kept -Encoding ascii

# --- authorized_keys -------------------------------------------------------
$agentSshDir = "C:\Users\$AgentUser\.ssh"
New-Item -ItemType Directory -Force -Path $agentSshDir | Out-Null
$authKeysPath = Join-Path $agentSshDir "authorized_keys"
Set-Content -Path $authKeysPath -Value $PublicKey -Encoding ascii
# Owner may be the agent or Administrators; both are accepted by sshd.
Set-StrictAcl -Path $agentSshDir -Directory -Accounts @($AgentUser, "NT AUTHORITY\SYSTEM", "BUILTIN\Administrators")
Set-StrictAcl -Path $authKeysPath -Accounts @($AgentUser, "NT AUTHORITY\SYSTEM", "BUILTIN\Administrators")
Write-Host "Installed public key to $authKeysPath"

# --- Firewall: only the assistant's Tailscale IP may reach TCP 22 ----------
$rule = Get-NetFirewallRule -Name "OpenSSH-Server-In-TCP" -ErrorAction SilentlyContinue
if ($rule) {
    Set-NetFirewallRule -Name "OpenSSH-Server-In-TCP" -Enabled True -Direction Inbound -Protocol TCP -Action Allow -LocalPort 22 -Profile Any -RemoteAddress $AllowedRemoteAddress
} else {
    New-NetFirewallRule -Name "OpenSSH-Server-In-TCP" -DisplayName "OpenSSH Server (sshd)" `
        -Enabled True -Direction Inbound -Protocol TCP -Action Allow `
        -LocalPort 22 -RemoteAddress $AllowedRemoteAddress -Profile Any | Out-Null
}
Write-Host "Firewall: TCP 22 only from $AllowedRemoteAddress"

# --- Host keys ---------------------------------------------------------------
# A fresh capability install has no host keys until the service first runs;
# sshd -t fails with "no hostkeys available" without them. Generate any
# missing host keys now (existing keys are left untouched).
$hostKeys = Get-ChildItem -Path $sshDir -Filter "ssh_host_*_key" -ErrorAction SilentlyContinue
if (-not $hostKeys) {
    $keygenExe = Join-Path (Split-Path $sshdExe) "ssh-keygen.exe"
    & $keygenExe -A
    if ($LASTEXITCODE -ne 0) { throw "ssh-keygen -A failed (exit $LASTEXITCODE); service not started." }
    Write-Host "Generated SSH host keys in $sshDir"
}
foreach ($keyFile in Get-ChildItem -Path $sshDir -Filter "ssh_host_*_key" -ErrorAction SilentlyContinue) {
    # Host private keys: owner SYSTEM, ACL exactly SYSTEM + Administrators.
    # ssh-keygen -A run as a user leaves that user with Modify, and sshd
    # (running as SYSTEM) then refuses to start.
    Set-StrictAcl -Path $keyFile.FullName -Owner "NT AUTHORITY\SYSTEM" `
        -Accounts @("NT AUTHORITY\SYSTEM", "BUILTIN\Administrators")
}

# --- Validate and start -----------------------------------------------------
& $sshdExe -t -f $configPath
if ($LASTEXITCODE -ne 0) { throw "sshd config validation failed; service not started." }
Set-Service sshd -StartupType Automatic
Start-Service sshd
Get-Service sshd | Select-Object Name, Status, StartType
Write-Host "Done. SSH accepts only $AgentUser with the installed key, only from $AllowedRemoteAddress."
