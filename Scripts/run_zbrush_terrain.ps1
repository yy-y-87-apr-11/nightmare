# Run a Nightmare terrain ZScript batch in ZBrush 2022 from the SSH
# (nightmare-agent) session. ZBrush 2022 has no headless/Python batch
# mode; the script file is passed as the launch argument and must
# auto-run via a top-level [If,1,...] block with NO dialogs, write its
# outputs into ThirdParty/ZBrushTerrain/Exports, and close ZBrush.
# This runner only kills the process it spawned, on timeout.
[CmdletBinding()]
param(
    [string]$ScriptName = "TerrainBatchTemplate.txt",
    [string]$MarkerName = "batch_probe.txt",
    [ValidateSet("", "RockCluster", "RubbleSlab", "MesaSilhouette", "GravelCluster", "CrackedEarthSlab", "All")]
    [string]$Motif = "",
    [int]$TimeoutSeconds = 120
)
$ErrorActionPreference = "Continue"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ZBrushExe = "D:\DDD\ZBrush 2022\ZBrush.exe"
if ($Motif -eq "All") {
    $AllOk = $true
    foreach ($M in @("RockCluster", "RubbleSlab", "MesaSilhouette", "GravelCluster", "CrackedEarthSlab")) {
        & $PSCommandPath -Motif $M -TimeoutSeconds $TimeoutSeconds
        if ($LASTEXITCODE -ne 0) { $AllOk = $false; Write-Host "ZBRUSH_TERRAIN motif $M FAILED - stopping batch"; break }
    }
    if ($AllOk) { Write-Host "ZBRUSH_TERRAIN ALL OK"; exit 0 } else { exit 1 }
}
$ScriptPath = Join-Path $ProjectRoot "Tools\ZBrush\$ScriptName"
$ExportsDir = Join-Path $ProjectRoot "ThirdParty\ZBrushTerrain\Exports"
$MarkerPath = Join-Path $ExportsDir $MarkerName

whoami
Write-Host "ZBRUSH_TERRAIN script=$ScriptPath marker=$MarkerPath timeout=${TimeoutSeconds}s"
if (-not (Test-Path $ZBrushExe)) { Write-Host "ZBRUSH_TERRAIN FAIL exe missing"; exit 2 }
if (-not (Test-Path $ScriptPath)) { Write-Host "ZBRUSH_TERRAIN FAIL script missing"; exit 2 }
New-Item -ItemType Directory -Force -Path $ExportsDir | Out-Null
if ($Motif -ne "") {
    $MotifIndex = @{ RockCluster = 1; RubbleSlab = 2; MesaSilhouette = 3; GravelCluster = 4; CrackedEarthSlab = 5 }[$Motif]
    $TemplatePath = Join-Path $ProjectRoot "Tools\ZBrush\TerrainBatchTemplate.txt"
    $ScriptPath = Join-Path $ProjectRoot "Tools\ZBrush\TerrainBatchRun.txt"
    (Get-Content $TemplatePath -Raw).Replace("__MOTIF_NAME__", $Motif).Replace("__MOTIF_INDEX__", "$MotifIndex") |
        Set-Content $ScriptPath -Encoding ASCII
    $MarkerPath = Join-Path $ExportsDir "batch_done_$Motif.txt"
    Write-Host "ZBRUSH_TERRAIN motif=$Motif index=$MotifIndex generated=$ScriptPath"
}
if (Test-Path $MarkerPath) { Remove-Item $MarkerPath -Force }

$Existing = @(Get-Process -Name ZBrush -ErrorAction SilentlyContinue)
if ($Existing.Count -gt 0) {
    Write-Host "ZBRUSH_TERRAIN FAIL ZBrush already running pid=$($Existing.Id -join ',') - not touching it"
    exit 3
}

$Proc = Start-Process -FilePath $ZBrushExe -ArgumentList "`"$ScriptPath`"" -PassThru
Write-Host "ZBRUSH_TERRAIN spawned pid=$($Proc.Id) session=$($Proc.SessionId)"
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class WinEnum {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  // Dismiss ONLY the known startup error dialog of our spawned process.
  // Any other dialog (license/activation/unknown) is left untouched and
  // the run times out, which is the correct fail-closed outcome.
  public static int DismissSaveError(uint want) {
    int clicks = 0;
    EnumWindows((h,l)=>{ uint pid; GetWindowThreadProcessId(h,out pid);
      if(pid==want){ var t=new StringBuilder(512); GetWindowText(h,t,512);
        string title = t.ToString();
        if(title=="Unable To Save File" || title=="FILE ERROR" || title=="WinTab"){
          EnumChildWindows(h,(ch,l2)=>{ var cc=new StringBuilder(256); GetClassName(ch,cc,256);
            var ct=new StringBuilder(256); GetWindowText(ch,ct,256);
            bool wantBtn = title!="FILE ERROR"
              ? cc.ToString()=="Button"
              : (cc.ToString()=="Button" && ct.ToString().Contains("&Y"));
            if(wantBtn){ SendMessage(ch,0x00F5,IntPtr.Zero,IntPtr.Zero); clicks++; }
            return true; }, IntPtr.Zero); } }
      return true; }, IntPtr.Zero);
    return clicks;
  }
  public static string ListFor(uint want) {
    var sb = new StringBuilder();
    EnumWindows((h,l)=>{ uint pid; GetWindowThreadProcessId(h,out pid);
      if(pid==want){ var t=new StringBuilder(512); GetWindowText(h,t,512);
        var c=new StringBuilder(256); GetClassName(h,c,256);
        sb.AppendLine("WIN vis="+IsWindowVisible(h)+" class="+c+" title='"+t+"'");
        EnumChildWindows(h,(ch,l2)=>{ var ct=new StringBuilder(1024); GetWindowText(ch,ct,1024);
          var cc=new StringBuilder(256); GetClassName(ch,cc,256);
          if(ct.Length>0) sb.AppendLine("  CHILD class="+cc+" text='"+ct+"'");
          return true; }, IntPtr.Zero); }
      return true; }, IntPtr.Zero);
    return sb.ToString();
  }
}
"@
$Deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$LastDiag = Get-Date
$MarkerSeen = $false
while ((Get-Date) -lt $Deadline) {
    if (Test-Path $MarkerPath) { $MarkerSeen = $true; break }
    $Proc.Refresh()
    if ($Proc.HasExited) { break }
    $Clicks = [WinEnum]::DismissSaveError([uint32]$Proc.Id)
    if ($Clicks -gt 0) { Write-Host "ZBRUSH_TERRAIN dismissed known startup file-error dialog x$Clicks" }
    if (((Get-Date) - $LastDiag).TotalSeconds -ge 15) {
        $LastDiag = Get-Date
        Write-Host "ZBRUSH_TERRAIN diag cpu=$([math]::Round($Proc.TotalProcessorTime.TotalSeconds,1))s wsMB=$([math]::Round($Proc.WorkingSet64/1MB)) title='$($Proc.MainWindowTitle)'"
    }
    Start-Sleep -Seconds 2
}
$Proc.Refresh()
if (-not $Proc.HasExited) {
    # Give a clean self-close a short grace period after the marker.
    if ($MarkerSeen -and $Proc.WaitForExit(15000)) { $Proc.Refresh() }
}
if (-not $Proc.HasExited) {
    Write-Host ([WinEnum]::ListFor([uint32]$Proc.Id))
    Write-Host "ZBRUSH_TERRAIN still running title='$($Proc.MainWindowTitle)' responding=$($Proc.Responding) - killing spawned pid only"
    Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
    $Clicks = [WinEnum]::DismissSaveError([uint32]$Proc.Id)
    if ($Clicks -gt 0) { Write-Host "ZBRUSH_TERRAIN dismissed known startup file-error dialog x$Clicks" }
    if (((Get-Date) - $LastDiag).TotalSeconds -ge 15) {
        $LastDiag = Get-Date
        Write-Host "ZBRUSH_TERRAIN diag cpu=$([math]::Round($Proc.TotalProcessorTime.TotalSeconds,1))s wsMB=$([math]::Round($Proc.WorkingSet64/1MB)) title='$($Proc.MainWindowTitle)'"
    }
    Start-Sleep -Seconds 2
}
$Proc.Refresh()
Write-Host "ZBRUSH_TERRAIN exited=$($Proc.HasExited) exitcode=$(if ($Proc.HasExited) { $Proc.ExitCode } else { 'n/a' }) marker=$MarkerSeen"
if (Test-Path $MarkerPath) {
    Write-Host "--- marker ---"
    Get-Content $MarkerPath | ForEach-Object { Write-Host $_ }
}
if ($Motif -ne "") {
    $StagePath = Join-Path $ExportsDir "batch_stage_$Motif.txt"
    if (Test-Path $StagePath) { Write-Host "stage: $(Get-Content $StagePath -Raw)" }
}
Write-Host "--- exports ---"
Get-ChildItem $ExportsDir -File -ErrorAction SilentlyContinue |
    Sort-Object Name | ForEach-Object { Write-Host "$($_.Name) $($_.Length)" }
if ($MarkerSeen) { Write-Host "ZBRUSH_TERRAIN OK"; exit 0 }
Write-Host "ZBRUSH_TERRAIN FAIL no marker (startup dialog / license / script error?)"
exit 1
