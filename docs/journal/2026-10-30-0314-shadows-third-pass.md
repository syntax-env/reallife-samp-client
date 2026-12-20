# 2026-10-30: Shadows third pass (#75)

## Done

- `wip/Code/Renderer/Shadows.cpp` went from 29 to 34 of its 39 functions matching. Newly matching:
  `RenderStaticShadows`, `RenderExtraPlayerShadows`, `GeneratePolysForStaticShadow`, `GunShotSetsOilOnFire` and
  `UpdatePermanentShadows`. No FAKEMATCH: each fix follows the DWARF's locals or the line table.
- Closer: `StoreShadowForVehicle` (1904 to 1968 against 1964, only register allocation left), `CastShadowEntityXYZ`
  (1768 to 1796 against 1800), `RenderStoredShadows` (rewritten to the DWARF's locals and the line table's nesting,
  1656 against 1652, closer but no longer the original's size), `StoreStaticShadow` (the `MaxDist` test order) and
  `CastShadowEntityXY` (5552 to 5548). The wip file's first comment says what's left in each.
- `CShadowCamera::GetRwCamera` is now inline in `src/Code/Renderer/RealTimeShadow.h` (the DWARF has it inlined, from
  the header's line 37); `make` stays identical.

## Learned

- Column numbers in the line table gave the nesting: with tab indentation, `UInt16 Brightness = useFullAlpha ? 255 :
  pShadow->Brightness;` puts the condition and the member load at the columns the DWARF lists, which also tells the
  block depth (six tabs) and so which `if`s enclose it. `RenderStoredShadows`, `UpdatePermanentShadows` and
  `StoreShadowForVehicle` all used enclosing `if`s where the draft had `continue`s or a `bool` local.
- New symptoms in `docs/symptoms/`: `(n - 2) * 3` against `n * 3 - 6` (a loop guard keeps `3n - 6 >= 1`), a negated
  product against a negated factor (decides whether an inlined global load is hoisted above an `if`/`else`), where a
  `CVector` copy sits among the arithmetic, a call result tested in each arm instead of through a `bool`, and
  Reassociate turning `x + n * -C` into `x - n * C`.
- A local `const`'s DWARF location gives its value: `ZCLIP` in `IntersectEntityRenderTriangleCB` is `0` (the vShad z
  tests), not the `-0.028` normal offset the draft had given it.
- In `StoreShadowForVehicle` the original computes `lengthParamW` with `CMaths::Sqrt(x * x + y * y)` on
  member-wise assigned `ParamW`/`ParamL` (no `Magnitude()` is inlined there), and tests
  `speed > 0.1f || bIsPlayerVehicle` (the line table puts `bIsPlayerVehicle` far right on the line).

## Next

- `CastShadowEntityXYZ`: the non-fade branch's `imv[2]` colour store gets merged with the fade branch's (the original
  keeps three stores); then the order of two hoisted GOT loads.
- `StoreStaticShadow`: the final `if (pFirstBunch)` comes out as a select; the original branches to the return-true
  block it shares with the early returns.
- `StoreShadowForVehicle`, `RenderStoredShadows`: register allocation only.
- `CastShadowEntityXY` (5548 against 5776) is the big one left; the unit can't move to `src/` until it matches or can
  be taken from the original (it isn't the original's size).
