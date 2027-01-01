# Art-pipeline scene capture: renders L_Dev from a camera via
# SceneCapture2D (NightmareCaptureSubsystem) and writes a PNG.
# Runs as nightmare-agent over SSH; no desktop Editor needed.
[CmdletBinding()]
param(
    [string]$OutName = "capture.png",
    [string]$Loc = "-2500,-2500,1500",
    [string]$Rot = "-30,45,0",
    [int]$TimeoutSeconds = 180,
    # Spawn Stamina/Speed/Jump pickups in a row on the lot (hover height,
    # frozen spin) + 180cm reference column, log PICKUPCAP mesh/bounds.
    [switch]$Pickups,
    # Frozen tracer row on the lot (bullet glow verification).
    [switch]$BulletGlow,
    [switch]$HoverHit,
    [switch]$WeaponModes,
    # Spawn walk/run players + shamble/attack enemies in a row and log
    # ANIMCAP limb-bone samples proving skeletal animation playback.
    [switch]$Anim,
    [switch]$DebuffEnemy,
    # Disable fog in the capture only (fence top-down verification).
    [switch]$NoFog,
    # Skip the temporary capture-only light: honest gameplay lighting.
    [switch]$NoLight,
    [switch]$Companions,
    # Companion bounds-recovery sequence: outside fence -> recovered.
    [switch]$CompanionRecovery,
    # Player bounds-recovery sequence: outside fence -> last safe ground.
    [switch]$PlayerRecovery,
    # HUD viewport screenshot: filled inventory + toast (UMG).
    [switch]$Hud,
    # Spectator proof: kill player, companion alive, viewport shot with observer HUD.
    [switch]$Spectator,
    [switch]$Possess,
    [switch]$GrabFeedback,
    [switch]$PossessEnemy,
    [switch]$PunchFeedback,
    [string]$ObserverSigns = "",
    [switch]$Weapon,
    [switch]$WeaponPose,
    [switch]$Menu,
    [switch]$MpMenu,
    # Main menu with fake host-lobby code row (layout only).
    [switch]$LobbyCode,
    [switch]$Settlement,
    [switch]$PauseMenu,
    # Viewport screenshot from the player camera at spawn (gameplay fog).
    [switch]$FogView,
    [switch]$PlayerView,
    [switch]$FirstPerson,
    # Viewport screenshot from the player camera south of the pickup
    # row facing north (label billboards aim at the player camera).
    [switch]$LabelView,
    # Fill item spawner to alive cap + log DISPERSEDCAP locations.
    [switch]$Dispersed,
    [switch]$Strafe,
    [int]$Gasp = 0,
    [switch]$Perf,
    [switch]$Props,
    # Lying coffin before/after two-hit break sequence.
    [switch]$CoffinBreak,
    # Player death fall sequence: _1_before/_2_falling/_3_pullback/_4_observer.
    [switch]$DeathFall,
    [switch]$Grenade,
    [switch]$Special,
    [switch]$FurnitureBreak,
    [int]$ResX = 0,
    [int]$ResY = 0,
    [double]$Delay = 5.0,
    [double]$RollOffset = 0.33,
    # Force perf preset for honest preset captures (low|high|auto).
    [string]$PerfPreset = ""
)
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "Resolve-UeEnv.ps1")
$UeRoot = (Resolve-UeEnv).UE_ROOT
$EditorExe = Join-Path $UeRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$UProject = Join-Path $ProjectRoot "Nightmare.uproject"
$OutDir = Join-Path $ProjectRoot "Saved\LoopEngineering"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutPath = Join-Path $OutDir $OutName
$LogPath = Join-Path $OutDir "capture.log"

$Args = @(
    "`"$UProject`"",
    "-game",
    "-RenderOffScreen",
    "-unattended", "-nosound", "-nosplash", "-nop4",
    "-NightmareCapture",
    "-abslog=`"$LogPath`""
)
if ($Pickups) {
    $env:NIGHTMARE_CAPTURE_PICKUPS = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "460,-1010,320" }
    if ($Rot -eq "-30,45,0") { $Rot = "-16,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_PICKUPS -ErrorAction SilentlyContinue
}
if ($BulletGlow) {
    $env:NIGHTMARE_CAPTURE_BULLET = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "400,-1120,280" }
    if ($Rot -eq "-30,45,0") { $Rot = "-8,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_BULLET -ErrorAction SilentlyContinue
}
if ($HoverHit) {
    $env:NIGHTMARE_CAPTURE_HOVERHIT = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "400,-1180,280" }
    if ($Rot -eq "-30,45,0") { $Rot = "-4,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_HOVERHIT -ErrorAction SilentlyContinue
}
if ($WeaponModes) {
    $env:NIGHTMARE_CAPTURE_WEAPON_MODES = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "450,-1250,340" }
    if ($Rot -eq "-30,45,0") { $Rot = "-6,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_WEAPON_MODES -ErrorAction SilentlyContinue
}
if ($NoFog) {
    $env:NIGHTMARE_CAPTURE_NOFOG = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_NOFOG -ErrorAction SilentlyContinue
}
if ($NoLight) {
    $env:NIGHTMARE_CAPTURE_NOLIGHT = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_NOLIGHT -ErrorAction SilentlyContinue
}
if ($Anim) {
    $env:NIGHTMARE_CAPTURE_ANIM = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "0,-1020,280" }
    if ($Rot -eq "-30,45,0") { $Rot = "-6,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_ANIM -ErrorAction SilentlyContinue
}
if ($DebuffEnemy) {
    $env:NIGHTMARE_CAPTURE_DEBUFF_ENEMY = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "60,-1450,340" }
    if ($Rot -eq "-30,45,0") { $Rot = "-6,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_DEBUFF_ENEMY -ErrorAction SilentlyContinue
}
if ($Gasp -gt 0) {
    $env:NIGHTMARE_CAPTURE_GASP = "$Gasp"
    $env:NIGHTMARE_CAPTURE_ANIM = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "0,-2350,430" }
    if ($Rot -eq "-30,45,0") { $Rot = "-9,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_GASP -ErrorAction SilentlyContinue
}
if ($Companions) {
    $env:NIGHTMARE_CAPTURE_COMPANIONS = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "0,-1500,420" }
    if ($Rot -eq "-30,45,0") { $Rot = "-14,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_COMPANIONS -ErrorAction SilentlyContinue
}
if ($CompanionRecovery) {
    $env:NIGHTMARE_CAPTURE_COMPANION_RECOVERY = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_COMPANION_RECOVERY -ErrorAction SilentlyContinue
}
if ($PlayerRecovery) {
    $env:NIGHTMARE_CAPTURE_PLAYER_RECOVERY = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_PLAYER_RECOVERY -ErrorAction SilentlyContinue
}
if ($WeaponPose) { $env:NIGHTMARE_CAPTURE_WEAPON_POSE = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_WEAPON_POSE -ErrorAction SilentlyContinue }
if ($Weapon -or $WeaponPose) {
    $env:NIGHTMARE_CAPTURE_WEAPON = "1"
    if ($Loc -eq "-2500,-2500,1500") { $Loc = "100,-1250,300" }
    if ($Rot -eq "-30,45,0") { $Rot = "-6,90,0" }
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_WEAPON -ErrorAction SilentlyContinue
}
if ($LobbyCode) {
    $env:NIGHTMARE_CAPTURE_LOBBY_CODE = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_LOBBY_CODE -ErrorAction SilentlyContinue
}
if ($Menu -or $MpMenu -or $LobbyCode -or $PauseMenu) {
    $env:NIGHTMARE_CAPTURE_MENU = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_MENU -ErrorAction SilentlyContinue
}
if ($MpMenu) {
    $env:NIGHTMARE_CAPTURE_MP_MENU = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_MP_MENU -ErrorAction SilentlyContinue
}
if ($PauseMenu) {
    $env:NIGHTMARE_CAPTURE_PAUSE_MENU = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_PAUSE_MENU -ErrorAction SilentlyContinue
}
if ($Settlement) {
    $env:NIGHTMARE_CAPTURE_SETTLEMENT = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_SETTLEMENT -ErrorAction SilentlyContinue
}
if ($Hud) {
    $env:NIGHTMARE_CAPTURE_HUD = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_HUD -ErrorAction SilentlyContinue
}
if ($Spectator) {
    $env:NIGHTMARE_CAPTURE_SPECTATOR = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_SPECTATOR -ErrorAction SilentlyContinue
}
if ($Possess) {
    $env:NIGHTMARE_CAPTURE_POSSESS = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_POSSESS -ErrorAction SilentlyContinue
}
if ($PossessEnemy) {
    $env:NIGHTMARE_CAPTURE_POSSESS_ENEMY = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_POSSESS_ENEMY -ErrorAction SilentlyContinue
}
if ($GrabFeedback) {
    $env:NIGHTMARE_CAPTURE_GRAB_FEEDBACK = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_GRAB_FEEDBACK -ErrorAction SilentlyContinue
}
if ($PunchFeedback) {
    $env:NIGHTMARE_CAPTURE_PUNCH_FEEDBACK = "1"
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_PUNCH_FEEDBACK -ErrorAction SilentlyContinue
}
if ($ObserverSigns -ne "") {
    $env:NIGHTMARE_CAPTURE_SPECTATOR = "1"
    $env:NIGHTMARE_CAPTURE_SIGN_STATE = $ObserverSigns
} else {
    Remove-Item Env:NIGHTMARE_CAPTURE_SIGN_STATE -ErrorAction SilentlyContinue
}
if ($FogView) { $env:NIGHTMARE_CAPTURE_FOGVIEW = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_FOGVIEW -ErrorAction SilentlyContinue }
if ($PlayerView) { $env:NIGHTMARE_CAPTURE_PLAYERVIEW = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_PLAYERVIEW -ErrorAction SilentlyContinue }
if ($FirstPerson) { $env:NIGHTMARE_CAPTURE_FIRSTPERSON = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_FIRSTPERSON -ErrorAction SilentlyContinue }
if ($LabelView) { $env:NIGHTMARE_CAPTURE_LABELVIEW = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_LABELVIEW -ErrorAction SilentlyContinue }
if ($Dispersed) { $env:NIGHTMARE_CAPTURE_DISPERSED = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_DISPERSED -ErrorAction SilentlyContinue }
if ($Strafe) { $env:NIGHTMARE_CAPTURE_STRAFE = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_STRAFE -ErrorAction SilentlyContinue }
if ($Perf) { $env:NIGHTMARE_CAPTURE_PERF = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_PERF -ErrorAction SilentlyContinue }
if ($Props) { $env:NIGHTMARE_CAPTURE_PROPS = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_PROPS -ErrorAction SilentlyContinue }
if ($CoffinBreak) { $env:NIGHTMARE_CAPTURE_COFFIN_BREAK = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_COFFIN_BREAK -ErrorAction SilentlyContinue }
if ($DeathFall) { $env:NIGHTMARE_CAPTURE_DEATHFALL = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_DEATHFALL -ErrorAction SilentlyContinue }
if ($Grenade) { $env:NIGHTMARE_CAPTURE_GRENADE = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_GRENADE -ErrorAction SilentlyContinue }
if ($Special) { $env:NIGHTMARE_CAPTURE_SPECIAL = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_SPECIAL -ErrorAction SilentlyContinue }
if ($FurnitureBreak) { $env:NIGHTMARE_CAPTURE_FURNITURE_BREAK = "1" } else { Remove-Item Env:NIGHTMARE_CAPTURE_FURNITURE_BREAK -ErrorAction SilentlyContinue }
$env:NIGHTMARE_CAPTURE_DELAY = "$Delay"
$env:NIGHTMARE_CAPTURE_ROLL_OFFSET = "$RollOffset"
$env:NIGHTMARE_CAPTURE_PATH = $OutPath
$env:NIGHTMARE_CAPTURE_LOC = $Loc
$env:NIGHTMARE_CAPTURE_ROT = $Rot
if ($PerfPreset -ne "") { $Args += "-NightmarePerf=$PerfPreset" }
if ($ResX -gt 0 -and $ResY -gt 0) {
    $Args += "-ResX=$ResX"
    $Args += "-ResY=$ResY"
    $Args += "-windowed"
}
Write-Host "Launching capture: $OutPath loc=$Loc rot=$Rot res=${ResX}x${ResY}"
$Proc = Start-Process -FilePath $EditorExe -ArgumentList $Args -PassThru
if (-not $Proc.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
    Write-Host "CAPTURE TIMEOUT"
    exit 1
}
if ((Test-Path $LogPath)) {
    Select-String -Path $LogPath -Pattern "GRENADECAP|GRENADE|DEATHFALLCAP|DEATHFALL|PROPCAP|PROPSHOVE|FLOORTRACE|PROPLOC|PICKUPCAP|ANIMCAP|DEBUFFCAP|ENEMY_DEBUFF|JUMPCAP|COMPANIONCAP|COMPANION_RECOVERY|RECOVERYCAP|PLAYER_RECOVERY|PLAYERRECOVERYCAP|HUDCAP|HUDTOAST|SPECTATORCAP|SPECTATOR|CAPTURE|FENCE|PICKUP visual|WEAPONCAP|WEAPON|MENUCAP|SETTLEMENTCAP|WESTERN|FOGCAP|LABELCAP|DISPERSEDCAP|FACECAP|PERFCAP|WESTERN fog" | ForEach-Object { Write-Host $_.Line }
}
if ($Grenade) {
    $SeqPath = $OutPath -replace '\.png$', '_2_blast.png'
    if (Test-Path $SeqPath) {
        $Item = Get-Item $SeqPath
        Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
        exit 0
    }
}
if ($DeathFall) {
    $SeqPath = $OutPath -replace '\.png$', '_4_observer.png'
    if (Test-Path $SeqPath) {
        $Item = Get-Item $SeqPath
        Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
        exit 0
    }
}
if ($CompanionRecovery -or $PlayerRecovery) {
    $SeqPath = $OutPath -replace '\.png$', '_2_recovered.png'
    if (Test-Path $SeqPath) {
        $Item = Get-Item $SeqPath
        Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
        exit 0
    }
}
if (Test-Path $OutPath) {
    $Item = Get-Item $OutPath
    Write-Host "CAPTURE OK $($Item.FullName) $($Item.Length) bytes"
    exit 0
}
Write-Host "CAPTURE FAIL no output; see $LogPath"
exit 1
