# 2026-10-25: FrontEnd chunk #50: four units from source, Telemetry to wip

**Done**
- From source: `MobileMenuImpl` (24 functions), `MobileMenuMap` (8, 10 KB), `MobileSettings`, `TapEffect`.
- `Telemetry` written in full (14 of 16) waits in `wip/Code/FrontEnd/`.
- Headers: `CFileMgr::ReadNoEndian`, the `Menu_ReadSetting`/`Menu_WriteSetting` templates (MobileMenu.h), the
  `CRadar` map/legend/blip functions, `CTouchInterface::CreateAll`/`IsPinchZooming`/`GetNumTouches`, inline
  `CHID::SetDeadFrames`, `CStats` additions, `TextureDatabaseRuntime::UpdateStreaming`, `LIB_PointerGetWheel`, the
  device chip/model enums in `OSSystem.h`, new `MobileMenuMap.h` and `TapEffect.h`, the Telemetry declarations.
  `make` stays identical.

**Learned**
- A switch's case order decides which of its strings stay in `.rodata` and which go into the function's literal
  pool (`Menu_MapRender`'s legend switch, written in `LG_xx` order rather than by value).
- Small `.data`/`.bss` alignment and string-tail differences against the piece (`""` merged into another object's
  string) come out right in the relink; check with `make`, not the object alone.

**Next**
- More chunks; the wip leftovers.
