param([string]$Round = "r1")
$ErrorActionPreference = "Continue"
$Root = Split-Path -Parent $PSScriptRoot
$Out = Join-Path $Root "Saved\LoopEngineering\batch1_$Round"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
Start-Transcript -Path (Join-Path $Out "transcript.txt") -Force | Out-Null
Write-Host "CAPTURE SCRIPT START $Round $(Get-Date)"
$Shots = @(
  @{Name="hotel_exterior"; Loc="-1100,-1150,190"; Rot="-3,90,0"; Mode="PlayerView"},
  @{Name="hotel_interior"; Loc="-1350,650,190"; Rot="-3,0,0"; Mode="FirstPerson"},
  @{Name="common_interior"; Loc="1350,700,190"; Rot="-3,180,0"; Mode="FirstPerson"},
  @{Name="backyard"; Loc="-1600,2050,190"; Rot="-3,20,0"; Mode="FirstPerson"},
  @{Name="street"; Loc="-1900,-800,190"; Rot="-3,0,0"; Mode="PlayerView"},
  @{Name="item_labels"; Loc="400,-950,190"; Rot="-8,90,0"; Mode="LabelView"}
)
foreach ($S in $Shots) {
  $Png = "batch1_${Round}_$($S.Name).png"
  if ($S.Mode -eq "LabelView") {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -LabelView -Delay 14 -TimeoutSeconds 240
  } elseif ($S.Mode -eq "FirstPerson") {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -PlayerView -FirstPerson -Loc $S.Loc -Rot $S.Rot -Delay 14 -TimeoutSeconds 240
  } else {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -PlayerView -Loc $S.Loc -Rot $S.Rot -Delay 14 -TimeoutSeconds 240
  }
  $Src = Join-Path $Root "Saved\LoopEngineering\$Png"
  if (Test-Path $Src) { Copy-Item $Src (Join-Path $Out $Png) -Force }
  $Log = Join-Path $Root "Saved\LoopEngineering\capture.log"
  if (Test-Path $Log) {
    Copy-Item $Log (Join-Path $Out "$($S.Name).log") -Force
    Select-String -Path $Log -Pattern "WESTERN fog|WESTERN ground|WESTERN scene|Failed to compile|shader.*error|LogMaterial.*Error|Material.*failed" |
      ForEach-Object { $_.Line } | Set-Content (Join-Path $Out "$($S.Name).grep.txt") -Encoding ascii
  }
  Write-Host "SHOT DONE $($S.Name)"
}
Write-Host "BATCH1 CAPTURES DONE $Round"

Stop-Transcript | Out-Null
