# Per-category audit of the minimal package (2027-01-01).
# A package is NOT complete if any category counts 0 -- total size
# and "it launches" have hidden missing-asset classes before
# (fonts, PAL closure, steam_appid.txt). Counts:
#   staged: exe/dll/pak/utoc/ucas/ttf/steam_appid/ini in
#           D:\DDD\agent\package-out\Windows
#   cooked: entries per Content root in the staged IoStore
#           container (UnrealPak -List on Nightmare-Windows.utoc;
#           IoStore cook leaves no loose .uasset to count).
#           Map/Audio/UI/Art + at least one .umap required.
# Writes package-out\package_audit.txt, exits 1 on any required 0.
param(
    [string]$PackageDir = 'D:\DDD\agent\package-out\Windows',
    [string]$ProjectDir = 'D:\DDD\agent\nightmare'
)
$ErrorActionPreference = 'Continue'
$lines = @()
$fail = $false

function Add-Count($Name, $Count, $Required) {
    $script:lines += ("{0}={1}" -f $Name, $Count)
    if ($Required -and $Count -eq 0) { $script:fail = $true }
}

if (-not (Test-Path $PackageDir)) {
    Write-Host "PKGAUDIT FAIL package dir missing: $PackageDir"
    exit 1
}
$staged = Get-ChildItem $PackageDir -Recurse -File
Add-Count 'staged_files' $staged.Count $true
Add-Count 'staged_bytes' (($staged | Measure-Object Length -Sum).Sum) $true
foreach ($ext in @('.exe', '.dll', '.pak', '.utoc', '.ucas', '.ttf', '.ini')) {
    Add-Count ("staged" + $ext) `
        @($staged | Where-Object { $_.Extension -eq $ext }).Count $true
}
Add-Count 'staged_steam_appid' `
    @($staged | Where-Object { $_.Name -eq 'steam_appid.txt' }).Count $true
# steam_appid must sit beside the game exe AND at package root.
$exeDir = Join-Path $PackageDir 'Nightmare\Binaries\Win64'
Add-Count 'steam_appid_beside_exe' `
    ([int](Test-Path (Join-Path $exeDir 'steam_appid.txt'))) $true
Add-Count 'steam_appid_package_root' `
    ([int](Test-Path (Join-Path $PackageDir 'steam_appid.txt'))) $true
Add-Count 'game_exe' `
    ([int](Test-Path (Join-Path $exeDir 'Nightmare.exe'))) $true
Add-Count 'launcher_exe' `
    ([int](Test-Path (Join-Path $PackageDir 'Nightmare.exe'))) $true

$utoc = Join-Path $PackageDir `
    'Nightmare\Content\Paks\Nightmare-Windows.utoc'
$unrealPak = 'D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealPak.exe'
if ((Test-Path $utoc) -and (Test-Path $unrealPak)) {
    $listPath = Join-Path (Split-Path $PackageDir -Parent) 'utoc_list.txt'
    & $unrealPak $utoc -List > $listPath 2>&1
    $counts = @{}
    $umap = 0
    $total = 0
    foreach ($line in Get-Content $listPath) {
        if ($line -match 'Nightmare/Content/([^/"]+)/') {
            $root = $Matches[1]
            $counts[$root] = 1 + [int]$counts[$root]
            ++$total
            if ($line -match '\.umap"') { ++$umap }
        }
    }
    Add-Count 'cooked_entries' $total $true
    foreach ($root in ($counts.Keys | Sort-Object)) {
        Add-Count ("cooked_" + $root) $counts[$root] $false
    }
    foreach ($req in @('Map', 'Audio', 'UI', 'Art')) {
        if ([int]$counts[$req] -eq 0) {
            $lines += ("cooked_required_{0}=0" -f $req)
            $fail = $true
        }
    }
    Add-Count 'cooked_umap' $umap $true
    # Every explicit seed (runtime string-loaded asset) must be in
    # the container. 2027-01-01: M_BulletGlow seed existed but the
    # PAL label predated it, so the package silently lacked the
    # material -- category counts alone did not catch it.
    $seedsPath = Join-Path $ProjectDir 'Scripts\package_seeds.txt'
    if (Test-Path $seedsPath) {
        $utocText = Get-Content $listPath -Raw
        $missing = @()
        foreach ($seed in Get-Content $seedsPath) {
            $seed = $seed.Trim()
            # Prefix seeds (directory or sfx_ style, no asset dot in
            # the last segment) are not single assets to look up.
            if (-not $seed -or $seed.EndsWith('/') -or
                ($seed -split '/')[-1] -notmatch '\.') { continue }
            $pkg = ($seed -split '\.')[0] -replace '^/Game/', ''
            if ($utocText -notmatch [regex]::Escape(
                    "Nightmare/Content/$pkg.")) {
                $missing += $seed
            }
        }
        Add-Count 'cooked_seed_missing' $missing.Count $false
        foreach ($m in ($missing | Select-Object -First 10)) {
            $lines += ("cooked_seed_missing_item=$m")
        }
        if ($missing.Count -gt 0) { $fail = $true }
    }
} else {
    $lines += 'cooked_utoc_missing=1'
    $fail = $true
}

$lines += if ($fail) { 'PKGAUDIT FAIL' } else { 'PKGAUDIT PASS' }
$out = Join-Path (Split-Path $PackageDir -Parent) 'package_audit.txt'
$lines | Set-Content $out -Encoding ascii
$lines | ForEach-Object { Write-Host $_ }
if ($fail) { exit 1 }
exit 0
