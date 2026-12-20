# 2026-11-30: PostEffects' PE_CLAMP kept as final (#956)

**Decided (maintainer):** `PE_CLAMP(x, lo, hi)`, `MAX(MIN(MIN(x, hi), hi), lo)`, stays as PostEffects' own clamp and
the FAKEMATCH tag goes. The game's clamps are spelled differently from unit to unit, each a separate copy of the same
clamp, so a PostEffects-specific spelling is expected. The comment keeps the mechanism and the ruled-out forms.

**Learned (the survey behind it):**
- About 17 plain `MAX(MIN(x, hi), lo)` sites: `AEVehicleAudioEntity`, `AEPedAudioEntity`, `Pad.cpp`, and
  `Camera.cpp`'s `Process_FollowPedWithMouse`.
- About 6 `MIN(MAX(x, lo), hi)` sites: `carctrl`, `General`, and `Camera.cpp`'s `Process_AimWeapon`,
  `Process_FollowPed_SA` and `Fade`.
- `Camera.cpp`'s own `#ifndef CLAMP` macro, used only by the three DW cameras.
- `Transmission.cpp`'s `CLAMP`.
- `MobileMenu.cpp`'s inline `Clamp` (about 30 uses).
- No other unit has the double `MIN`, and the PC executable has no clamp at this point.
