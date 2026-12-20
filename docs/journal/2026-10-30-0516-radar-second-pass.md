# 2026-10-30: Radar second pass (#59)

## Done

- `wip/Code/FrontEnd/Radar.cpp` went from 57 to 67 of 70 matching functions, and the draft's functions now come out
  in the original object's order. Left: `DrawEntityBlip` (8 bytes short), `DrawBlips` (44 bytes long, bigger frame)
  and `DrawRotatingRadarSprite` (same size, scheduling). The unit stays in `wip/` (its first comment has the details).
- No FAKEMATCH. `LineRadarBoxCollision`'s condition order, which the last session found by trying all six orders,
  is what the columns say: with tab indentation, `(y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio)` puts the
  first `&&` at column 20, as in the original. Its register swap came from the interpolation instead: the columns
  give `(end.y - start.y) * fRatio + start.y`.

## Learned

- Compiling a variant written with tabs and comparing our line table's columns with the original's (row by row,
  lines relative to the function) settles an expression's shape quickly: `LineRadarBoxCollision`,
  `IsPointInsideRadar` (`if(pt.x < -1 || pt.x > 1) return false;` twice, integer literals),
  `CalculateBlipAlpha` (`if(!gMobileMenu.DisplayingMap && AlphaMultiplier < 6.0f)`, `AlphaMultiplier /= 6.0f`,
  a `UInt32 FadeVal` that the return truncates: the `uxtb`), `HasThisBlipBeenRevealed`
  (`if (ZonesRevealed >= 80 || GetCurrentZoneLockedOrUnlocked(...)) return true; return false;` inside the outer `if`).
- `GetActualBlipArrayIndex` matched in several shapes on its own, but its inlined copies told them apart: the DWARF's
  locals (`UInt32 ReferenceIndexOfThisBlip`, `int32 ArrayIndex`), the columns (`ReferenceIndexOfThisBlip ==
  ms_RadarTrace[...]`, a nested `if (bTrackingBlip) { return ArrayIndex; } return -1;`) and the callers
  (`SetShortRangeCoordBlip` keeps the select, the setters thread the `!= -1` test). `SetCoordBlipAppearance` then
  needed `if (BlipType == BLIPTYPE_COORDS && Appearance <= ENEMY)` (both tests on one line, at depth 2).
- `DrawMap`'s `cmp #1` vs `cbz` was `if (!CGameLogic::IsCoopGameGoingOn())` with the single-player branch first (the
  call's column is one past the condition's); its last difference was a literal-pool constant: `0.59999996` is
  `(0.9f - 0.3f)` folded in float (`docs/symptoms/float-constant-from-a-folded-difference.md`).
- Function order in the object: four definitions were out of source order (the DWARF's decl lines give it), and
  `SetRadarMarkerState` (empty) has to be referenced between `SetEntityBlip` and `ClearBlipForEntity`; with that,
  `StreamRadarSections(const CVector &)`'s tail call `b.w` offset matched (it only depended on the layout).
- `Draw3dMarkers`' literal pool order follows the switch's block order (ISel walks blocks in reverse post-order):
  three or four empty `case`s with a `break` after the contact case reorder them
  (`docs/symptoms/empty-cases-reorder-switch-blocks.md`).
- `DrawYouAreHereSprite`'s fall-through was GlobalOpt shrinking the function-local `static bool8 ToDisplayPlayer =
  true` into an inverted flag in `.bss`; the original's is in `.data`
  (`docs/symptoms/static-bool-shrunk-to-an-inverted-flag.md`).
- `SetupAirstripBlips`' inlined `SetCoordBlip` scheduled the constant 8 differently until `PoolIndex = 0` moved after
  `position` (the store columns give each field's line; `PoolIndex` can't be at line 2095, which is `nColour`).

## Next

- `DrawBlips`: the frame (16 bytes) and the GOT hoist order; the line table's nesting is in the draft's first comment.
- `DrawRotatingRadarSprite`: why the original computes the last corner's `cos`/`sin` before the widget width.
- `DrawEntityBlip`: not looked at this session.
