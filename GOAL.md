# Project Goal — Real Life Roleplay Hookless Cross-Platform SA-MP Client

## North Star
Build a brand-new, **hookless, cross-platform SA-MP 0.3.7 / Real Life Roleplay client** compiled directly on top of the 100% matching GTA:SA Android v2.10 C++ decompilation, hosted as a standalone repository at **https://github.com/syntax-env/reallife-samp-client** (`main`, GPLv3), with **zero binary hooking** (no ARMHook, GlossHook, ShadowHook, or hardcoded RVAs).

A single platform-independent `port/samp/` codebase runs across:
1. **Windows PC (`port/windows/`)** — Native 64-bit PC client (MSYS2 `CLANG64`, SDL2 borderless fullscreen `1920x1080`, ANGLE D3D11/GLES2, OpenAL, transparent WebView2 CEF overlay, full PC SA-MP keybindings, 100% native resolution, classic bottom-left radar).
2. **Android (`port/android/` + `:gtasa-boot-test` / Launcher)** — Production mobile target (`arm64-v8a` + `armeabi-v7a`, NDK 26, zero proprietary `.so`s, built-in OpenAL Soft, Android Soft Keyboard + touch controls).
3. **iOS (`port/ios/`, next major platform once PC & Android are shipped)** — Native UIKit + EAGL/ANGLE + OpenAL port sharing the exact same `port/samp/` codebase.

---

## Core Architecture
```
gtasa-android-matching/ (origin -> https://github.com/syntax-env/reallife-samp-client.git)
├── src/                  # 100% matching GTA:SA v2.10 engine (#ifdef SAMP_BUILD / #ifdef GTASA_WINDOWS clean hooks)
├── port/
│   ├── samp/             # 100% platform-independent SA-MP client (SHARED by Win/Android/iOS)
│   │   ├── samp_engine_hooks.h/.cpp   # Clean C++ engine callbacks (zero binary hooks)
│   │   ├── core/SampClient.h/.cpp     # RakNet 0.3.7 handshake, RPCs, OnFoot/InCar/Passenger/Aim/Bullet sync
│   │   ├── core/SampRpcWorld.h/.cpp   # Extended world RPCs (VehicleParamsEx, Money, Wanted, Explosions, MapIcons, MoveObject, ChatBubble, etc.)
│   │   ├── pools/SampWorldPools.h/.cpp# Direct C++ Ped, Vehicle, Object, AttachedObject, ApplyAnim pools
│   │   ├── reallife/                  # Real Life RP protocols: OmpCefHandshake/Kcp/Crypto (220), SampVoiceClient (222), KillFx (252), ZoneDome (253), OutfitSystem (254)
│   │   └── ui/SampOverlay.h/.cpp      # Pure RenderWare RwIm2D Dear ImGui (zero raw GL, Khmer + Latin TTF, chat/dialogs/scoreboard/3D nametags/TextDraws)
│   ├── windows/          # Native Windows x64 (SDL2 borderless fullscreen, ANGLE GLES2, OpenAL, CefWebView2Win)
│   ├── android/          # Android NDK 26 (arm64-v8a / armeabi-v7a, OpenAL Soft built-in)
│   └── ios/              # (Planned) Native iOS UIKit + ANGLE/EAGL + OpenAL
```

---

## Current Status & Milestones

### Milestone 1 — Engine Bring-up & Hookless Core (DONE)
- [x] Standalone `libGTASA.so` builds with Android NDK 26 (zero proprietary `.so`s).
- [x] Clean `#ifdef SAMP_BUILD` engine hooks (`on_game_init_once`, `on_game_initialised`, `on_game_process`, `on_render_world`, `on_render_2d`, `on_render_ped`, `on_touch_event`, `on_game_shutdown`, `UseCJWalk`).
- [x] Full SA-MP 0.3.7 handshake (`ID_AUTH_KEY` with 32-bit `arch_ulong` SHA-1, `RPC_ClientJoin` with SampVoice v11 trailer, `RPC_InitGame`, `RPC_RequestClass`, `RPC_RequestSpawn`, `RPC_Spawn`).
- [x] Pure RenderWare `RwIm2D` ImGui overlay (`{RRGGBB}` chat, Khmer + Segoe UI font, sync HUD, all 6 SA-MP dialog styles, scoreboard, 3D nametags, 3D text labels, TextDraws, Kill Feed).
- [x] Direct C++ World Pools (`CCivilianPed`, `CCarCtrl::CreateCarForScript`, `CObject::Create`, `CWorld::Add/Remove`).

### Milestone 2 — Native Windows x64 PC Client Experience (DONE)
- [x] MSYS2 `CLANG64` + SDL2 + ANGLE (D3D11/GLES2) + OpenAL + WebView2 (`~1.5s` incremental Ninja rebuild).
- [x] Borderless fullscreen (`1920x1080` DPI-aware `permonitorv2`, `Alt+Enter` toggle to/from `1280x720`).
- [x] Native PC scale: 100% render resolution (`MS_Resolution=100`), full draw distance (`100`), max visuals/reflections, free-aim (`TM_FREE_AIM`), classic bottom-left PC radar (`360Default1280x720.cfg`), mobile touch buttons & quick bar hidden on PC.
- [x] Full PC SA-MP keybindings (`HIDKeyboardPC.cpp`: `F`/`Enter` driver, `G` passenger via `CTaskComplexEnterCarAsPassenger`, `Space` sprint/handbrake, `Shift` jump, `RMB` aim, `LMB`/`LCtrl` fire/nitro, `Q`/`E`/wheel weapons, `V` camera, `H`/`CapsLock` horn, `C` crouch, `2`/`+` sub-mission/landing gear, `MMB` look back, plus `N`/`Y`/`Alt` SA-MP keys).
- [x] Standalone GitHub repo created at `https://github.com/syntax-env/reallife-samp-client` (no longer a fork).

### Milestone 3 — Full Core SA-MP 0.3.7 Sync & World Parity (DONE)
- [x] Outgoing & incoming `OnFootSync` (surfing on vehicles/objects, special actions, animation ID/flags, remote crouch/jump/special actions), `InCarSync` (fixed quaternion sign + siren/landingGear/trainSpeed/trailer/horn), `PassengerSync` (16-bit bitfield + driveBy), `TrailerSync`, `UnoccupiedSync` (outgoing & incoming with full orientation + turnSpeed), `SpectatorSync`, `AimSync` (real weaponState/aspectRatio + remote ped aiming), `BulletSync` (player/vehicle/object/actor + damage + `RPC_PlayerGiveTakeDamage` + `RPC_GiveDamageActor` + killer/weapon `RPC_Death`), `StatsUpdate`, `WeaponsUpdate`, `MarkersSync`.
- [x] Protocol timing & resilience: `ID_TIMESTAMP` stripping, server send-rate timers from `RPC_InitGame`, auto-reconnect on disconnect/timeout/full, `RPC_GameModeRestart`, `RPC_SetInteriorId`, dynamic `GRAVITY` hook (`RPC_ScrSetGravity`), `RPC_ScrSetPlayerDrunkLevel`.
- [x] Full extended world RPCs & pools in `SampRpcWorld.cpp` & `SampWorldPools.cpp`: Actor Pool (7 RPCs), GangZone Pool (4 RPCs), Vehicle Damage/Tires/Destruction/Trailers/Tuning/Paintjob/Respray (`RPC_DamageVehicle`, `RPC_VehicleDestroyed`, `RPC_ScmEvent`, `RPC_ScrLinkVehicle`, `RPC_ScrRemoveComponent`, `RPC_ScrNumberPlate`, full `NewVehicleWire` mod/damage loading), Spectator & Camera (`RPC_ScrPlayerSpectatePlayer`, `RPC_ScrPlayerSpectateVehicle`, `RPC_ScrAttachCameraToObject`), Object Attach/Material, AudioStream, FightingStyle/WeaponSkill/Team/ShowNameTag, plus `EnterVehicle`, `ExitVehicle`, `VehicleParamsEx`, `HaveSomeMoney`, `ResetMoney`, `SetPlayerWantedLevel`, `SetWeaponAmmo`, `SetSpecialAction`, `SetPlayerName`, `CreateExplosion`, `PlaySound`, `SetMapIcon`, `DisableMapIcon`, `RemoveBuilding`, `MoveObject`, `StopObject`, `ChatBubble`, `SetWorldBounds`, `ConnectionRejected`.
- [x] `ApplyPlayerAnimation` (`ANIM\ANIM.IMG` registered, `MODEL_MALE01` preloaded, `STRFLAG_PRIORITY_LOAD | STRFLAG_MISSION_REQUIRED`), `RPC_ScrSetPlayerAttachedObject` (`CPools::GetObjectRef` handle), and `RPC_InitGame` `bUseCJWalk` (normal ped walk/run on non-CJ skins).
- [x] Safe spawn control unlock (`UnlockGameControls()` — WASD works immediately after spawn without opening/closing Map).
- [x] Cross-platform gameplay parity: default SA-MP Hitman weapon skills (`999` / `WEAPONSKILL_PRO`) for moving/strafing while aiming & shooting + fixed `RPC_ScrSetPlayerSkillLevel` local/remote routing, and disabled single-player vehicles, traffic, NPCs, helis, interior enter/exit doors, and garage triggers under `#ifdef SAMP_BUILD`.

### Milestone 4 — Real Life Roleplay Custom Protocols (DONE)
- [x] Packet `220`: Aurora / OMP CEF (`OmpCefHandshake` + KCP + NaCl crypto + local HTTP/VFS bridge + transparent `CefWebView2Win` overlay with 1:1 PC `RasterizationScale(1.0)` and `WS_EX_LAYERED` toggle for interactive clicks vs click-through gameplay; verified 17/17 packs, login, character select, fishing, HUD, speedometer, inventory).
- [x] Packet `222`: SampVoice v3.1 (`SampVoiceClient` — 48 kHz Opus UDP + OpenAL playback/capture).
- [x] Packet `252`: KillFx / KillStack (`RealLifeProtocols`).
- [x] Packet `253`: ZoneDome (`RealLifeProtocols`).
- [x] Packet `254`: PedClothes / OutfitSystem (`OutfitSystem.cpp` — direct RenderWare modular DFF clumps + 2253 tattoo defs + `SampHook_OnRenderPed`).

### Milestone 5 — Production Release & Polish (ACTIVE NEXT)
- [ ] **Windows PC Release Packaging:**
  - Fix in-world shutdown crash at `gtasa.exe+0x4950A` (`_rwFreeListFreeReal` during `CGame::Shutdown()`).
  - Embed app icon (`.rc`) + `-mwindows` release flag (no console window) + `package_windows.ps1` bundler (`RealLifeSA.exe` + 7 runtime DLLs + `WebView2Loader.dll` + `gamedata/`).
  - Optional Inno Setup installer or PC Launcher (nickname/server config + CDN updater) + GitHub Actions Windows release workflow.
- [ ] **Android Production Parity & Integration:**
  - [x] Rebuilt & verified `:gtasa-boot-test:assembleDebug` (`arm64-v8a` + `armeabi-v7a`) on LDPlayer 9 with all latest sync/animation/outfit/CEF/voice fixes, redesigned Liquid-Glass Tactical Quick-Keys Dock (`< / ... | Y N F H | ALT C SPC | TAB ESC`, Android & iOS only, pure RenderWare `RwIm2D`), and cleaned up `BootTestActivity` (removed redundant `INV`/`PHONE`/`TAB` buttons).
  - [ ] Integrate hookless `libGTASA.so` into the main Android Launcher (`app/`).
- [ ] **iOS Port (`port/ios/`):**
  - [x] Native UIKit + EAGL (OpenGL ES 2.0) + OpenAL + transparent WKWebView CEF overlay + iOS Soft Keyboard sharing `port/samp/`, plus GitHub Actions `macos-15` workflow (`.github/workflows/ios-ipa.yml`) building sideloadable `RealLifeSA-iOS-arm64.ipa` with zero MacBook/Xcode required.
  - [ ] Sideload & verify on physical iPhone (`Sideloadly` / `AltStore` / `TrollStore`) with `data-Iphone` in Files app (`On My iPhone -> RealLifeSA`).

---

## Non-Negotiable Rules
1. **Zero binary hooks.** Every engine integration goes through clean `#ifdef SAMP_BUILD` hooks in `port/samp/samp_engine_hooks.h`.
2. **Keep `port/samp/` 100% platform-independent.** No Android JNI, Win32, or Objective-C inside `port/samp/`. Guard PC-only engine overrides with `#ifdef GTASA_WINDOWS` / `#ifdef _WIN32`.
3. **UI stays pure RenderWare `RwIm2D`.** Never write raw OpenGL/GLES2 calls in `SampOverlay`.
4. **Never break Android `arm64-v8a` when editing shared `src/`.** Always verify both Windows x64 and Android `arm64-v8a` builds before committing.
5. **Commit and push every verified fix/feature** to `https://github.com/syntax-env/reallife-samp-client.git` (`main`).
