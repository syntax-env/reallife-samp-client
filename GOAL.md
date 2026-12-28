# Project Goal — Real Life Roleplay Hookless Cross-Platform SA-MP Client

## North Star
Build a brand-new, **hookless, cross-platform SA-MP 0.3.7 / Real Life Roleplay client** compiled directly on top of the 100% matching GTA:SA Android v2.10 C++ decompilation, hosted as a standalone repository at **https://github.com/syntax-env/reallife-samp-client** (`main`, GPLv3), with **zero binary hooking** (no ARMHook, GlossHook, ShadowHook, or hardcoded RVAs).

A single platform-independent `port/samp/` codebase runs across:
1. **Windows PC (`port/windows/` + `port/launcher_pc/`)** — Native 64-bit PC client (MSYS2 `CLANG64`, SDL2 borderless fullscreen `1920x1080`, ANGLE D3D11/GLES2, OpenAL, transparent WebView2 CEF overlay, full PC SA-MP keybindings, 100% native resolution, classic bottom-left radar) paired with a Flutter Desktop PC Launcher and Inno Setup dist installer (`%LOCALAPPDATA%\RealLifeRoleplay`).
2. **Android (`port/android/` + `gtasa-boot-test` / `port/launcher_flutter/`)** — Production mobile target (`arm64-v8a` + `armeabi-v7a`, NDK 26, zero proprietary `.so`s, built-in OpenAL Soft, Android Soft Keyboard + touch controls + CEF-aligned CMD bar).
3. **iOS (`port/ios/` + `port/launcher_flutter/`)** — Native UIKit + EAGL (OpenGL ES 2.0) + OpenAL + transparent WKWebView CEF overlay + sideloadable `.ipa` built via GitHub Actions (`macos-15`).
4. **Auto-Update & Version Controller API (`update-api/`)** — Self-hosted Node.js (Express, Pterodactyl-ready) API serving per-platform version control (`minVersion` force-update / `latestVersion` / `maintenance`), SHA-256 gamedata diff manifests (`common` + `windows`/`android`/`ios`), and resumable HTTP `Range` (`206`) downloads.

---

## Core Architecture
```
gtasa-android-matching/ (origin -> https://github.com/syntax-env/reallife-samp-client.git)
├── src/                      # 100% matching GTA:SA v2.10 engine (#ifdef SAMP_BUILD / #ifdef GTASA_WINDOWS clean hooks)
├── port/
│   ├── samp/                 # 100% platform-independent SA-MP client (SHARED by Win/Android/iOS)
│   │   ├── samp_engine_hooks.h/.cpp   # Clean C++ engine callbacks (zero binary hooks)
│   │   ├── core/SampClient.h/.cpp     # RakNet 0.3.7 handshake, RPCs, OnFoot/InCar/Passenger/Aim/Bullet sync
│   │   ├── core/SampRpcWorld.h/.cpp   # Extended world RPCs (VehicleParamsEx, Menus, AudioStream, ObjectMaterial, MapIcons, etc.)
│   │   ├── core/SampAudioStream.h/.cpp# Cross-platform URL audio streaming (RPC_ScrPlayAudioStream / StopAudioStream)
│   │   ├── pools/SampWorldPools.h/.cpp# Direct C++ Ped, Vehicle, Object, Material/MaterialText, AttachedObject, ApplyAnim pools
│   │   ├── reallife/                  # Real Life RP protocols: OmpCefHandshake/Kcp/Crypto (220), SampVoiceClient (222), KillFx (252), ZoneDome (253), OutfitSystem (254)
│   │   └── ui/SampOverlay.h/.cpp      # Pure RenderWare RwIm2D Dear ImGui (zero raw GL, Khmer + Latin TTF, obsidian glass dialogs, CEF-fitted CMD bar, mobile Quick-Keys)
│   ├── windows/              # Native Windows x64 (SDL2 borderless fullscreen, ANGLE GLES2, OpenAL, CefWebView2Win)
│   ├── android/              # Android NDK 26 (arm64-v8a / armeabi-v7a, OpenAL Soft built-in)
│   ├── ios/                  # Native iOS UIKit + EAGL + OpenAL + WKWebView CEF (.github/workflows/ios-ipa.yml)
│   ├── launcher_flutter/     # Shared Flutter Launcher UI (Android/iOS/Windows) + UpdateService + WindowsPcBackend
│   └── launcher_pc/          # Windows Desktop Flutter runner + Inno Setup 6 dist installer (installer/RealLifeSetup.iss, build_dist.ps1)
├── update-api/               # Self-hosted Node.js Express Auto-Update & Version Controller API (Pterodactyl SERVER_PORT ready)
└── dist/                     # Compiled Windows PC dist installer (RealLife-SA-MP-Setup-<ver>.exe)
```

---

## Current Status & Milestones

### Milestone 1 — Engine Bring-up & Hookless Core (DONE)
- [x] Standalone `libGTASA.so` builds with Android NDK 26 (zero proprietary `.so`s).
- [x] Clean `#ifdef SAMP_BUILD` engine hooks (`on_game_init_once`, `on_game_initialised`, `on_game_process`, `on_render_world`, `on_render_2d`, `on_render_ped`, `on_touch_event`, `on_game_shutdown`, `UseCJWalk`).
- [x] Full SA-MP 0.3.7 handshake (`ID_AUTH_KEY` with 32-bit `arch_ulong` SHA-1, `RPC_ClientJoin` with SampVoice v11 trailer, `RPC_InitGame`, `RPC_RequestClass`, `RPC_RequestSpawn`, `RPC_Spawn`).
- [x] Pure RenderWare `RwIm2D` ImGui overlay (`{RRGGBB}` chat, Khmer + Bahnschrift/Segoe UI fonts, sync HUD, dark obsidian glass dialogs with aligned tablist columns & arrow-key auto-scroll, compact CEF-fitted CMD/Chat bar, scoreboard, 3D nametags, 3D text labels, TextDraws, Kill Feed).
- [x] Direct C++ World Pools (`CCivilianPed`, `CCarCtrl::CreateCarForScript`, `CObject::Create`, `CWorld::Add/Remove`).

### Milestone 2 — Native Windows x64 PC Client Experience (DONE)
- [x] MSYS2 `CLANG64` + SDL2 + ANGLE (D3D11/GLES2) + OpenAL + WebView2 (`~1.5s` incremental Ninja rebuild).
- [x] Borderless fullscreen (`1920x1080` DPI-aware `permonitorv2`, `Alt+Enter` toggle to/from `1280x720`).
- [x] Native PC scale: 100% render resolution (`MS_Resolution=100`), full draw distance (`100`), max visuals/reflections, free-aim (`TM_FREE_AIM`), classic bottom-left PC radar (`360Default1280x720.cfg`), mobile touch buttons & quick bar hidden on PC.
- [x] Full PC SA-MP keybindings + fixed Windows WASD/ESC keyboard stall caused by `KK_PAUSE` input queue flood (`SDL.cpp`, `HID.cpp`, `Pad.cpp`, `LIBInput.cpp`).
- [x] Standalone GitHub repo at `https://github.com/syntax-env/reallife-samp-client`.

### Milestone 3 — Full Core SA-MP 0.3.7 Sync & World Parity (DONE)
- [x] Outgoing & incoming `OnFootSync`, `InCarSync`, `PassengerSync`, `TrailerSync`, `UnoccupiedSync`, `SpectatorSync`, `AimSync`, `BulletSync`, `StatsUpdate`, `WeaponsUpdate`, `MarkersSync`.
- [x] Protocol timing & resilience: `ID_TIMESTAMP` stripping, server send-rate timers from `RPC_InitGame`, auto-reconnect, `RPC_GameModeRestart`, `RPC_SetInteriorId`, dynamic `GRAVITY`, `RPC_ScrSetPlayerDrunkLevel`.
- [x] Full extended world RPCs & pools: Actor Pool, GangZone Pool, Vehicle Damage/Tires/Tuning/Paintjob/Respray, Spectator & Camera, Object Attach, **Object Materials & Material Text** (`RPC_ScrSetObjectMaterial` + `SetObjectMaterialText`), **Audio Streams** (`SampAudioStream`, `RPC_ScrPlayAudioStream`/`StopAudioStream`), **SA-MP Menus** (`InitMenu`/`ShowMenu`/`HideMenu` + `MenuSelect`/`MenuQuit`), `ForceSpawnSelection`, `ToggleClock`, `ToggleWidescreen`, `EnableStuntBonus`, `ApplyPlayerAnimation`, `SetPlayerAttachedObject`, Hitman weapon skills (`999`), single-player traffic/NPC/interior suppression.

### Milestone 4 — Real Life Roleplay Custom Protocols & Visual Polish (DONE)
- [x] Packet `220`: Aurora / OMP CEF (`OmpCefHandshake` + KCP + NaCl crypto + local HTTP/VFS bridge + transparent `CefWebView2Win` / Android `WebView` / iOS `WKWebView`).
- [x] Packet `222`: SampVoice v3.1 (`SampVoiceClient` — 48 kHz Opus UDP + OpenAL playback/capture).
- [x] Packet `252`: KillFx / KillStack (`RealLifeProtocols`).
- [x] Packet `253`: ZoneDome (`RealLifeProtocols`).
- [x] Packet `254`: PedClothes / OutfitSystem (`OutfitSystem.cpp` — direct RenderWare modular DFF clumps + 2253 tattoo defs + balanced FiveM/Reduto skin lighting compensating for Mobile's `1.5x` `EMU_LIGHT_BRIGHTNESS_SCALE`, `0.22x` soft fill backlight, and matte skin specular removal in `RQES2ShaderBuilder.cpp`).

### Milestone 5 — Cross-Platform Launcher, Auto-Updater & Production Release (ACTIVE)
- [x] **Cross-Platform Auto-Update & Version Controller API (`update-api/`):**
  - Node.js Express API with `GET /api/v1/version` (`minVersion` force-update, `latestVersion` banner, `maintenance`), `GET /api/v1/manifest/:platform` (`ETag`/`304`), `GET /api/v1/files/:platform/*` (HTTP `Range` `206` resumable downloads), Bearer-protected Admin endpoints, CLI manifest builder (`build-manifest.js`), CLI sync client (`sync-client.js`), and Pterodactyl `SERVER_PORT` support.
  - Pure-Dart `UpdateService` integrated into `port/launcher_flutter/` with `.rl_manifest_cache.json` fast verification, `Range` resume, streaming SHA-256, and force-update / maintenance UI locks.
- [x] **Windows PC Flutter Launcher & Dist Installer (`port/launcher_pc/`):**
  - Reuses 100% of `port/launcher_flutter/` UI with native `WindowsPcBackend` (`SAMP/settings.ini`, live UDP SA-MP server query, crash log capture, `%LOCALAPPDATA%\RealLifeRoleplay` gamedata directory).
  - GitHub Actions workflow (`.github/workflows/windows-launcher.yml`) builds `RealLifeSA-PC-Launcher-win64.zip`.
  - Inno Setup 6 dist installer (`port/launcher_pc/installer/RealLifeSetup.iss`, `build_dist.ps1`) compiles `dist/RealLife-SA-MP-Setup-1.0.0.exe` (**18.46 MB**), packing `gtasa.exe` (stripped 11.59 MB) + all 8 runtime DLLs into `%LOCALAPPDATA%\RealLifeRoleplay` and creating Desktop & Start Menu shortcuts.
- [x] **Android Production Parity (`gtasa-boot-test`):**
  - Rebuilt & verified `arm64-v8a` + `armeabi-v7a` `libGTASA.so` and Debug APK with balanced outfit lighting, mobile `CMD` quick button, and compact CEF-fitted CMD/Chat bar.
- [x] **iOS Port (`port/ios/`):**
  - Fixed CMake 4.x compatibility in `thirdparty/opus/CMakeLists.txt` and `.github/workflows/ios-ipa.yml` for GitHub Actions `macos-15` IPA builds.
- [x] **In-World Shutdown Crash Fixed:** Fixed 64-bit `RwFreeList` alignment & null-freelist teardown crash (`_rwFreeListFreeReal` during `RwEngineStop`) in `src/RWMBR/SDK/src/plcore/bamemory.cpp` and added `SampOverlay::Shutdown()` in `SampClient::OnGameShutdown()` (`ExitCode=0` verified live).
- [x] **Encrypted `reallife.img` (`RL01` ChaCha20) & Expanded Collision Pool (`NUM_COL_SLOTS = 512`):**
  - Implemented sector-seekable RFC 8439 ChaCha20 decryption (`port/samp/reallife/ImgCrypto.h/.cpp`) integrated into `CStreaming::LoadCdDirectory` (`FileLoader_overlay.cpp`) and `CdStreamOpen`/`CdStreamThread` (`eecdstream_osw.cpp`) across Windows, Android, and iOS, plus fast native-OpenSSL Node.js CLI packer/unpacker (`tools/rl_img_crypt.js`).
  - Expanded `CColStore` pool from `255` → `512` slots (`ColStore.h/.cpp`, `ColModel.h`, `Streaming.h`, keeping `CColAccelItem` bit-compatible with stock `CINFO.BIN`) so custom `.col` archives in `reallife.img` never overflow.
- [ ] **Remaining Before Public Launch:**
  - Deploy `update-api/` to Pterodactyl (with HTTPS domain) and bake the live `apiBaseUrl` + public SA-MP server `IP:port` into `launcher_bridge.dart` / `windows_pc_backend.dart`, then rebuild the final PC installer, Android Release APK, and iOS IPA.
  - Sideload & verify `RealLifeSA-iOS-arm64.ipa` on a physical iPhone.

---

## Non-Negotiable Rules
1. **Zero binary hooks.** Every engine integration goes through clean `#ifdef SAMP_BUILD` hooks in `port/samp/samp_engine_hooks.h`.
2. **Keep `port/samp/` 100% platform-independent.** No Android JNI, Win32, or Objective-C inside `port/samp/`. Guard PC-only engine overrides with `#ifdef GTASA_WINDOWS` / `#ifdef _WIN32`.
3. **UI stays pure RenderWare `RwIm2D`.** Never write raw OpenGL/GLES2 calls in `SampOverlay`.
4. **Never break Android `arm64-v8a` when editing shared `src/`.** Always verify both Windows x64 and Android `arm64-v8a` builds before committing.
5. **Commit and push every verified fix/feature** to `https://github.com/syntax-env/reallife-samp-client.git` (`main`).
