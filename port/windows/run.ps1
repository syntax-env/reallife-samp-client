param(
    [string]$DataDir = "C:\CL\SA-MP-Mobile-Launcher\Launcher-Iphone\data-Iphone",
    [switch]$Build
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$BuildDir = Join-Path $RepoRoot "build\windows-x64"
$ExePath  = Join-Path $BuildDir "gtasa.exe"

$env:PATH = "C:\msys64\clang64\bin;C:\msys64\usr\bin;" + $env:PATH

if ($Build -or -not (Test-Path $ExePath)) {
    Write-Host "[GTASA-Win] Building gtasa.exe..."
    & ninja -C $BuildDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$env:GTASA_DATA = $DataDir
Write-Host "[GTASA-Win] Launching $ExePath (GTASA_DATA=$DataDir)"
& $ExePath
