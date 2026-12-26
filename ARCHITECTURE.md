# Real Life Roleplay SA-MP — Project Architecture

Cross-platform, hookless SA-MP 0.3.7 / Real Life Roleplay client built directly on top of the 100% matching GTA:SA Android v2.10 C++ decompilation, with a shared Flutter Launcher (`Windows` / `Android` / `iOS`) and self-hosted Pterodactyl Auto-Update & Version Controller API.

---

## 1. System Architecture

![Real Life Roleplay Cross-Platform SA-MP Client Architecture](docs/architecture.png)

```mermaid
flowchart TD
    subgraph Core["Shared Engine & Multiplayer Core (C++)"]
        SRC["src/ — GTA:SA Android v2.10 C++ Decompilation\n(guarded with #ifdef SAMP_BUILD)"]
        SAMP["port/samp/ — 100% Platform-Independent SA-MP 0.3.7\nSync · Pools · Outfits · SampVoice 48kHz · CEF · ImGui RW"]
        SRC <--> SAMP
    end

    subgraph Platforms["Platform Targets"]
        WIN["Windows PC (port/windows/)\ngtasa.exe · SDL2 + ANGLE GLES2 + CEF OSR"]
        AND["Android (port/android/)\nlibGTASA.so · arm64-v8a + armeabi-v7a"]
        IOS["iOS (port/ios/)\nRealLifeSA.app · arm64 + CoreText + WebKit"]
    end

    SAMP --> WIN
    SAMP --> AND
    SAMP --> IOS

    subgraph Packages["Launchers & Release Packages (Shared UI: port/launcher_flutter/)"]
        WINPKG["Windows PC Installer\nport/launcher_pc/ · Inno Setup (~20 MB)"]
        ANDPKG["Android Release APK\n../gtasa-boot-test/ (~68 MB)"]
        IOSPKG["iOS Sideload IPA\nGitHub Actions macos-15 (RealLifeSA.ipa)"]
    end

    WIN --> WINPKG
    AND --> ANDPKG
    IOS --> IOSPKG

    subgraph Infra["Live Infrastructure"]
        API["Pterodactyl Update API (Node.js Express)\n199.119.136.178:15070 (server 0ecca430)\n• /api/v1/version\n• /api/v1/manifest/:platform (SHA-256)\n• /api/v1/releases/:platform\n• /api/v1/files/:platform/* (HTTP Range 206)"]
        SRV["Live SA-MP / open.mp Server\n199.119.136.178:7777\n• Real Life Roleplay · weapon-config.inc\n• Aurora CEF (KCP) · SampVoice UDP"]
    end

    WINPKG <--> API
    ANDPKG <--> API
    IOSPKG <--> API

    WIN <--> SRV
    AND <--> SRV
    IOS <--> SRV
```

---

## 2. Folder Structure

```text
c:\CL\SA-MP-Mobile-Launcher\                 # Parent Monorepo
├── gtasa-android-matching\                  # Main Cross-Platform Engine Repo (origin/main)
│   ├── src\                                 # GTA:SA Android v2.10 C++ decompilation
│   │                                        # (custom SA-MP hooks guarded with #ifdef SAMP_BUILD)
│   ├── port\
│   │   ├── samp\                            # 100% Platform-Independent SA-MP 0.3.7 Client
│   │   │   ├── samp_engine_hooks.h/.cpp     #   Hookless callbacks between GTA:SA & SA-MP
│   │   │   ├── core\                        #   SampClient, SampRpcWorld, SampAudioStream
│   │   │   ├── pools\                       #   SampWorldPools (peds, vehicles, surfing, tires)
│   │   │   ├── reallife\                    #   OmpCefHandshake, SampVoiceClient, OutfitSystem
│   │   │   └── ui\                          #   SampOverlay (pure RenderWare ImGui), PauseMenu
│   │   ├── windows\                         # Windows x64 platform (SDL2, ANGLE GLES2, CEF OSR)
│   │   ├── android\                         # Android NDK arm64-v8a & armeabi-v7a glue
│   │   ├── ios\                             # iOS arm64 (IOSApp.mm, CoreText, WebKit)
│   │   ├── launcher_flutter\                # Shared Flutter UI + Auto-Updater (all 3 platforms)
│   │   └── launcher_pc\                     # Windows Flutter Launcher + Inno Setup installer
│   ├── update-api\                          # Pterodactyl Node.js Auto-Update & Version API
│   │   ├── src\                             #   server.js (auto-rebuilds manifests), manifest.js
│   │   ├── config\versions.json             #   Version control, maintenance, server IP/port
│   │   ├── manifests\                       #   windows.json, android.json, ios.json (SHA-256)
│   │   └── storage\                         #   common/, mobile/, windows/, releases/{android,windows}
│   ├── thirdparty\                          # RakNet, ImGui, Opus, CEF, WebView2, libpng, mpg123
│   ├── build\                               # Compiled outputs (windows-x64, android-arm64/armv7)
│   ├── dist\                                # Built Windows installer (RealLife-SA-MP-Setup-1.0.0.exe)
│   └── .github\workflows\                   # CI builds (iOS Sideload IPA, Windows Launcher)
│
├── gtasa-boot-test\                         # Android Gradle App wrapper (packages Flutter + libGTASA.so)
│   └── build\outputs\apk\release\           #   reallife-boot-test-release.apk
├── server\                                  # Server scripts & CEF web assets
├── Launcher-Iphone\                         # Legacy iOS IPA tooling/reference
└── pc-asi\                                  # Legacy PC ASI reference
```

---

## 3. Build & Release Pipeline

| Target | Build Command | Output | Distribution Endpoint |
|---|---|---|---|
| **Windows Engine** | `ninja -C build/windows-x64` + `llvm-strip` | `gtasa.exe` (~12 MB) | `storage/windows/gtasa.exe` + `/api/v1/manifest/windows` |
| **Windows Installer** | `port\launcher_pc\installer\build_dist.ps1 -Version 1.0.0` | `RealLife-SA-MP-Setup-1.0.0.exe` (~20 MB) | `/api/v1/releases/windows` |
| **Android Release** | `ninja` (`arm64`+`armv7`) + `gradlew clean assembleRelease` | `RealLife-SA-MP-Android.apk` (~68 MB) | `/api/v1/releases/android` |
| **iOS Sideload** | `gh workflow run "iOS Sideload IPA" --ref main` | `RealLifeSA.ipa` | GitHub Actions artifact → `/api/v1/releases/ios` |
