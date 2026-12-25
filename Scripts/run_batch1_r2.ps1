$ErrorActionPreference = "Continue"
Set-Location (Split-Path -Parent $PSScriptRoot)
& .\Scripts\build_and_test.ps1 -SkipTests
& .\Scripts\run_batch1_captures.ps1 -Round r2
