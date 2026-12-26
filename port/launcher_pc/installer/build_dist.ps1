# Builds a clean dist installer: dist\RealLife-SA-MP-Setup-<version>.exe
# Layout installed:
#   {app}\reallife_pc_launcher.exe
#   {app}\flutter_windows.dll
#   {app}\data\
#   {app}\gamedata\gtasa.exe + all required runtime DLLs (SDL2, ANGLE, OpenAL, libc++, WebView2, etc.)

param(
    [string]$Version = "1.0.0",
    [string]$LauncherDir = "build\windows-launcher\app",
    [string]$GtasaExe = "build\windows-x64\gtasa.exe"
)

$ErrorActionPreference = "Stop"
$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..\..")
Push-Location $repoRoot

try {
    $stageDir = Join-Path $repoRoot "build\windows-launcher\dist-stage"
    $stageGd  = Join-Path $stageDir "gamedata"
    $distDir  = Join-Path $repoRoot "dist"

    if (Test-Path $stageDir) { Remove-Item -Recurse -Force $stageDir }
    New-Item -ItemType Directory -Force -Path $stageGd, $distDir | Out-Null

    # 1. Stage clean Flutter PC launcher root
    $srcLauncher = Resolve-Path $LauncherDir
    Copy-Item -Force (Join-Path $srcLauncher "reallife_pc_launcher.exe") $stageDir
    Copy-Item -Force (Join-Path $srcLauncher "flutter_windows.dll") $stageDir
    Copy-Item -Recurse -Force (Join-Path $srcLauncher "data") (Join-Path $stageDir "data")

    # 2. Stage gtasa.exe (stripped release copy) + all game runtime DLLs into gamedata/
    $binDir = "C:\msys64\clang64\bin"
    $env:PATH = "$binDir;" + $env:PATH

    $dstGtasa = Join-Path $stageGd "gtasa.exe"
    if (Test-Path $GtasaExe) {
        Copy-Item -Force $GtasaExe $dstGtasa
        if (Get-Command llvm-strip -ErrorAction SilentlyContinue) {
            llvm-strip --strip-debug $dstGtasa
        }
    } elseif (Test-Path (Join-Path $srcLauncher "gamedata\gtasa.exe")) {
        Copy-Item -Force (Join-Path $srcLauncher "gamedata\gtasa.exe") $dstGtasa
    } else {
        throw "gtasa.exe not found at $GtasaExe"
    }

    $dllNames = @(
        "SDL2.dll", "SDL3.dll", "libiconv-2.dll",
        "libEGL.dll", "libGLESv2.dll", "libopenal-1.dll",
        "libwinpthread-1.dll", "libc++.dll", "zlib1.dll", "WebView2Loader.dll"
    )
    foreach ($dll in $dllNames) {
        $fromGd   = Join-Path $srcLauncher "gamedata\$dll"
        $fromRoot = Join-Path $srcLauncher $dll
        $fromWin  = Join-Path $repoRoot "build\windows-x64\$dll"
        $fromMsys = Join-Path $binDir $dll
        if (Test-Path $fromGd)        { Copy-Item -Force $fromGd   $stageGd }
        elseif (Test-Path $fromRoot)  { Copy-Item -Force $fromRoot $stageGd }
        elseif (Test-Path $fromWin)   { Copy-Item -Force $fromWin  $stageGd }
        elseif (Test-Path $fromMsys)  { Copy-Item -Force $fromMsys $stageGd }
        else { Write-Warning "Optional DLL not found: $dll" }
    }

    # 3. Locate Inno Setup Compiler (ISCC.exe)
    $isccCandidates = @(
        "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
        "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
        "C:\Program Files\Inno Setup 6\ISCC.exe"
    )
    $iscc = $isccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $iscc) {
        throw "Inno Setup 6 (ISCC.exe) not found. Install via: winget install JRSoftware.InnoSetup"
    }

    $issPath = Join-Path $PSScriptRoot "RealLifeSetup.iss"
    Write-Host "[Dist] Compiling installer with $iscc ..."
    & $iscc "/DAppVersion=$Version" "/DStageDir=$stageDir" "/DOutputDir=$distDir" $issPath
    if ($LASTEXITCODE -ne 0) { throw "ISCC failed with exit code $LASTEXITCODE" }

    $outExe = Join-Path $distDir "RealLife-SA-MP-Setup-$Version.exe"
    $sizeMb = [math]::Round((Get-Item $outExe).Length / 1MB, 2)
    Write-Host "[Dist] SUCCESS: $outExe ($sizeMb MB)"
} finally {
    Pop-Location
}
