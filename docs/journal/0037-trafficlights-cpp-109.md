# 2026-10-19: trafficlights.cpp (#109)

**Done**

- `Code/Control/trafficlights.cpp` builds from source (14 functions, 5.8 KB, gta-reversed as the guide); the library
  is identical with 75 units from source.
- New partial headers from the DWARF: `Core/TimeCycle.h` (with the inline `GetSpriteSize`/`GetSpriteBrightness`/
  `GetLightsOnGroundBrightness`), `Renderer/Coronas.h`, `pointlights.h`, `Shadows.h`, `Control/gamelogic.h`,
  `trafficlights.h`, `FrontEnd/MobileSettings.h` (`Get` inline); `CLightAttr`, `CBrightLights`, `CShinyTexts`,
  `ThePaths`. `CVector::operator/=` now multiplies by `oof = 1.0f / f`, the local the DWARF records.

**Learned**

- Four more symptom rows: literal pool order follows phi (variable) order, a `switch` keeps a select-chain value,
  `MAX(50, x)` vs `MAX(x, 50)` changes InstCombine's select folding, and `return a && b` vs `if (...) return true`.
- `DisplayActualLight`'s pedestrian light corners: the original's `V1` is gta-reversed's `vecCorner2`.

**Next**

- More unit chunks: `fluff.cpp` (#70), `RWMBR/SDK/world` (2/5) (#28).
