# Agent Instructions — Hookless Cross-Platform SA-MP (`gtasa-android-matching`)

> **Read [GOAL.md](./GOAL.md) first** to understand the project North Star, architecture, current milestone, and active blockers.

## Repository Identity
- **Remote:** `https://github.com/syntax-env/reallife-samp-client.git` (branch `main`)
- **Purpose:** Brand-new, hookless, cross-platform SA-MP 0.3.7 / Real Life Roleplay client built directly on top of the 100% matching GTA:SA Android v2.10 C++ decompilation, with shared Flutter Launcher (`Windows` / `Android` / `iOS`) and self-hosted Auto-Update & Version Controller API.
- **Parent Monorepo:** `c:\CL\SA-MP-Mobile-Launcher` (Android boot-test APK in `gtasa-boot-test/`, server scripts/CEF in `server/`).

## Fast Build & Run Commands (Windows PowerShell 5.1 — use `;`, never `&&`)

### 1. Windows PC Engine (`gtasa.exe`, ~1.5s incremental rebuild)
- **Build:**
  ```powershell
  $env:PATH = "C:\msys64\clang64\bin;C:\msys64\usr\bin;" + $env:PATH; ninja -C build/windows-x64
  ```
- **Run (uses local game data in `%LOCALAPPDATA%\RealLifeRoleplay`):**
  ```powershell
  $env:PATH = "C:\msys64\clang64\bin;" + $env:PATH; $env:GTASA_DATA = "$env:LOCALAPPDATA\RealLifeRoleplay"; .\build\windows-x64\gtasa.exe
  ```
- **Deploy `gtasa.exe` to local game folder (required for Flutter UI shortcut):**
  ```powershell
  $env:PATH = "C:\msys64\clang64\bin;" + $env:PATH; Copy-Item -Force .\build\windows-x64\gtasa.exe "$env:LOCALAPPDATA\RealLifeRoleplay\gtasa.exe"; llvm-strip --strip-debug "$env:LOCALAPPDATA\RealLifeRoleplay\gtasa.exe"
  ```
- **Symbolize crash RVAs:**
  ```powershell
  $env:PATH = "C:\msys64\clang64\bin;" + $env:PATH; llvm-symbolizer -e build/windows-x64/gtasa.exe 0x140XXXXXX
  ```

### 2. Windows PC Flutter Launcher & Dist Installer
- **Run portable PC launcher:**
  ```powershell
  .\build\windows-launcher\app\reallife_pc_launcher.exe
  ```
- **Build Inno Setup dist installer (`dist/RealLife-SA-MP-Setup-<ver>.exe`):**
  ```powershell
  powershell -ExecutionPolicy Bypass -File port\launcher_pc\installer\build_dist.ps1 -Version 1.0.0
  ```
- **GitHub Actions PC Launcher build:** `.github/workflows/windows-launcher.yml` (uploads `RealLifeSA-PC-Launcher-win64.zip`).

### 3. Android `arm64-v8a` & `armeabi-v7a` (NDK 26.2.11394342, zero proprietary `.so`s)
- **Build `libGTASA.so`:**
  ```powershell
  C:\Users\Asus\AppData\Local\Android\Sdk\cmake\3.22.1\bin\ninja.exe -C build/android-arm64; C:\Users\Asus\AppData\Local\Android\Sdk\cmake\3.22.1\bin\ninja.exe -C build/android-armv7
  ```
- **Build Debug APK:**
  ```powershell
  Push-Location ..\gtasa-boot-test; .\gradlew.bat assembleDebug --no-daemon --console=plain; Pop-Location
  ```

### 4. iOS Sideload IPA (GitHub Actions `macos-15`)
- **Trigger build:**
  ```powershell
  gh workflow run "iOS Sideload IPA" --ref main
  ```

### 5. Cross-Platform Auto-Update & Version Controller API (`update-api/`)
- **Build per-platform SHA-256 manifests & start API (Pterodactyl `SERVER_PORT` compatible):**
  ```powershell
  Push-Location update-api; npm run manifest; npm start; Pop-Location
  ```

## Key Source Locations
- **Engine Hooks:** `port/samp/samp_engine_hooks.h` / `.cpp`
- **SA-MP Core, Sync & Audio Streams:** `port/samp/core/SampClient.cpp`, `SampRpcWorld.cpp`, `SampAudioStream.cpp`
- **World Pools (Peds/Vehicles/Objects/Materials):** `port/samp/pools/SampWorldPools.cpp`
- **Real Life Protocols & Outfits:** `port/samp/reallife/OmpCefHandshake.cpp`, `SampVoiceClient.cpp`, `OutfitSystem.cpp`, `RealLifeProtocols.cpp`
- **Pure RenderWare ImGui Overlay:** `port/samp/ui/SampOverlay.cpp`
- **Windows Platform Layer:** `port/windows/` (`CMakeLists.txt`, `platform/OSWrapperWindows.cpp`, `platform/SDL.cpp`, `platform/CefWebView2Win.cpp`, `platform/Stubs.cpp`)
- **Android Platform Layer:** `port/android/` (`CMakeLists.txt`, `Stubs.cpp`)
- **iOS Platform Layer:** `port/ios/` (`CMakeLists.txt`, `platform/IOSApp.mm`)
- **Shared Flutter Launcher & Auto-Updater:** `port/launcher_flutter/lib/` (`bridge/launcher_bridge.dart`, `services/update_service.dart`, `services/windows_pc_backend.dart`, `screens/play_tab.dart`)
- **Windows PC Launcher & Installer:** `port/launcher_pc/` (`lib/main.dart`, `installer/RealLifeSetup.iss`, `installer/build_dist.ps1`)
- **Update & Version Controller API:** `update-api/` (`src/server.js`, `src/manifest.js`, `src/semver.js`, `config/versions.json`, `scripts/build-manifest.js`, `scripts/sync-client.js`)

## Hard Rules
1. Guard all custom engine changes inside `src/` with `#ifdef SAMP_BUILD` (or `#ifdef GTASA_WINDOWS` for Windows-only fixes).
2. Keep `port/samp/` 100% platform-independent (shared across Windows, Android, and iOS).
3. Keep `SampOverlay` pure RenderWare `RwIm2D` (zero raw GL calls).
4. Always verify both Windows (`ninja -C build/windows-x64`) and Android (`ninja -C build/android-arm64`) builds before committing C++ changes.
5. Note: root `.gitignore` ignores `lib` directories; when adding new Dart files under `port/launcher_flutter/lib/` or `port/launcher_pc/lib/`, stage them with `git add -f`.
6. Commit and push verified fixes immediately to `origin main`.
7. Whenever `gtasa.exe` changes or is committed, also copy and strip it into `C:\Users\Asus\AppData\Local\RealLifeRoleplay\gtasa.exe`.
