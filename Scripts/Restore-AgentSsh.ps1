<#
.SYNOPSIS
  Undo Harden-AgentSsh.ps1 and return sshd to a stopped, manual state.

.DESCRIPTION
  Run in an elevated PowerShell on the user's PC. This script:
    1. Stops sshd and sets its startup type to Manual, so it does not
       start on boot and only runs when started by hand.
    2. Removes the assistant's public key from
       C:\Users\nightmare-agent\.ssh\authorized_keys (other keys, if
       any, are kept; the file is deleted if it becomes empty).
    3. Removes the OpenSSH-Server-In-TCP firewall rule, releasing
       TCP 22 (no inbound SSH rule remains; the port is closed, not
       opened to everyone).
    4. Restores sshd_config from the oldest pre-hardening backup
       created by Harden-AgentSsh.ps1 (sshd_config.bak-* without the
       hardening marker), if one exists. The newest backup is not
       used: re-running the hardening script backs up the already
       hardened config, so the newest backup may itself be hardened.

  Note: after restoring, sshd_config returns to its pre-hardening
  content, which may allow password login. The service stays stopped
  and Manual and no firewall rule opens port 22, so nothing is exposed
  unless sshd is started by hand later. Re-run Harden-AgentSsh.ps1 to
  re-apply the restrictions.
#>
[CmdletBinding()]
param(
    [string]$AgentUser = "nightmare-agent",
    [string]$PublicKey = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOmo1umHUPuv9eXprxS67BzrffpUiNNTWju4z/XJGGIC hatch"
)

$ErrorActionPreference = "Stop"

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw "Run this script in an elevated (Administrator) PowerShell."
}

# --- Stop sshd and set Manual ----------------------------------------------
$service = Get-Service sshd -ErrorAction SilentlyContinue
if ($service) {
    if ($service.Status -eq "Running") {
        Write-Host "Stopping sshd..."
        Stop-Service sshd -Force
    }
    Set-Service sshd -StartupType Manual
    Write-Host "sshd stopped, startup type set to Manual."
} else {
    Write-Host "sshd service not found; nothing to stop."
}

# --- Remove the assistant's public key --------------------------------------
$authKeysPath = "C:\Users\$AgentUser\.ssh\authorized_keys"
if (Test-Path $authKeysPath) {
    $keyBody = ($PublicKey -split '\s+')[1]
    $remaining = Get-Content $authKeysPath | Where-Object { $_ -notmatch [regex]::Escape($keyBody) }
    if ($remaining) {
        Set-Content -Path $authKeysPath -Value $remaining -Encoding ascii
        Write-Host "Removed assistant key from $authKeysPath (other keys kept)."
    } else {
        Remove-Item $authKeysPath -Force
        Write-Host "Removed assistant key and deleted empty $authKeysPath."
    }
} else {
    Write-Host "No authorized_keys at $authKeysPath; nothing to remove."
}

# --- Release TCP 22: remove the inbound firewall rule -----------------------
$rule = Get-NetFirewallRule -Name "OpenSSH-Server-In-TCP" -ErrorAction SilentlyContinue
if ($rule) {
    Remove-NetFirewallRule -Name "OpenSSH-Server-In-TCP"
    Write-Host "Removed firewall rule OpenSSH-Server-In-TCP; TCP 22 released (closed)."
} else {
    Write-Host "Firewall rule OpenSSH-Server-In-TCP not found; TCP 22 already released."
}

# --- Restore sshd_config from the oldest pre-hardening backup ---------------
# Harden-AgentSsh.ps1 backs up the config on every run, so after a re-run
# the newest backup contains the hardened config. Pick the oldest backup
# that does not carry the hardening marker instead.
$sshDir = Join-Path $env:ProgramData "ssh"
$configPath = Join-Path $sshDir "sshd_config"
$backups = Get-ChildItem -Path $sshDir -Filter "sshd_config.bak-*" -ErrorAction SilentlyContinue |
    Sort-Object LastWriteTime
$backup = $backups |
    Where-Object { (Get-Content $_.FullName -Raw) -notmatch "Nightmare agent hardening" } |
    Select-Object -First 1
if (-not $backup -and $backups) { $backup = $backups | Select-Object -First 1 }
if ($backup) {
    Copy-Item $backup.FullName $configPath -Force
    Write-Host "Restored sshd_config from $($backup.Name)."
} else {
    Write-Host "No sshd_config backup found; config left as-is."
}

if ($service) {
    Get-Service sshd | Select-Object Name, Status, StartType
}
Write-Host "Done. sshd is stopped and Manual, assistant key removed, TCP 22 released."
