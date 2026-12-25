param([string]$Round = "r1")
$ErrorActionPreference = "Continue"
whoami
$Root = Split-Path -Parent $PSScriptRoot
$Out = Join-Path $Root "Saved\LoopEngineering\batch4_$Round"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
Start-Transcript -Path (Join-Path $Out "transcript.txt") -Force | Out-Null
Write-Host "BATCH4 CAPTURE START $Round $(Get-Date)"
$Shots = @(
  @{Name="hotel_wall"; Loc="-1380,-720,190"; Rot="-6,90,0"; Mode="PlayerView"},
  @{Name="hotel_interior"; Loc="-1680,360,190"; Rot="-20,38,0"; Mode="FirstPerson"},
  @{Name="common_interior"; Loc="1620,430,190"; Rot="-19,138,0"; Mode="FirstPerson"},
  @{Name="street"; Loc="-1850,-820,190"; Rot="-9,2,0"; Mode="PlayerView"},
  @{Name="backyard"; Loc="-1650,2060,190"; Rot="-15,8,0"; Mode="FirstPerson"},
  @{Name="item_labels"; Loc="400,-950,190"; Rot="-8,90,0"; Mode="LabelView"}
)
foreach ($S in $Shots) {
  $Png = "batch4_${Round}_$($S.Name).png"
  if ($S.Mode -eq "LabelView") {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -LabelView -Delay 18 -TimeoutSeconds 240
  } elseif ($S.Mode -eq "FirstPerson") {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -PlayerView -FirstPerson -Loc $S.Loc -Rot $S.Rot -Delay 18 -TimeoutSeconds 240
  } else {
    & (Join-Path $PSScriptRoot "capture_scene.ps1") -OutName $Png -PlayerView -Loc $S.Loc -Rot $S.Rot -Delay 18 -TimeoutSeconds 240
  }
  $Src = Join-Path $Root "Saved\LoopEngineering\$Png"
  if (Test-Path $Src) { Copy-Item $Src (Join-Path $Out $Png) -Force }
  $Log = Join-Path $Root "Saved\LoopEngineering\capture.log"
  if (Test-Path $Log) {
    Copy-Item $Log (Join-Path $Out "$($S.Name).log") -Force
    Select-String -Path $Log -Pattern "selfmade decals|WESTERN fog|Failed to compile|shader.*error|LogMaterial.*Error|Material.*failed|Nanite.*[Ww]arning" |
      ForEach-Object { $_.Line } | Set-Content (Join-Path $Out "$($S.Name).grep.txt") -Encoding ascii
  }
  Write-Host "SHOT DONE $($S.Name)"
}
Write-Host "BATCH4 CAPTURES DONE $Round"
Stop-Transcript | Out-Null
