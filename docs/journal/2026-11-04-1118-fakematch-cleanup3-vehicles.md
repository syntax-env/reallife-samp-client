# FAKEMATCH cleanup round 3: Automobile, Vehicle, Transmission, specialfx, PostEffects

Issues #811, #735, #238, #936, #956, led with the arm64 oracle (`docs/decompiling.md` §5.5). `make` and
`make ARCH=arm64` identical before and after; `make fakematches` 73 to 70.

## Done

- **#936 `CMirrors::RenderMirrorBuffer`'s Screen loop: the original's shape.** The stepped `pScreenDefs` pointer gives
  the original's code on armv7 *and* arm64 (fully unrolled); `pScreenDefs[Screen].` and `Screens8Track[Screen].` fail
  on both (1120/1296 and 1280/1436 bytes). With the local pointer only having a use when it's stepped, the tag goes.
- **#811 `SpawnFlyingComponent`'s `zz`: the original's shape.** `GetMatrix().GetUp().z` swaps the product's operands
  on arm64 too (`fmadd s5, s5, s6` against the original's `s6, s5`), `GetMatrix().zz` (a CMatrix member in the
  DWARF) gives both originals; no inlined call at that line contradicts it.
- **#811 `ProcessEntityCollision`'s model-before-type test: the original's shape.** Type first is 8 bytes over on
  armv7 and 4 on arm64; with the line table's single 8178:39 location for the sequence, the tag goes.

## Learned (not solved)

- **#238 Transmission clamp:** the arm64 original computes `x < 0.1`, `x > 1` and `x <= 1` as bools (`cset lt`,
  `cset gt`, `cset le`), selects 0.1/1 on `lt & le` (`tst`) and guards with `lt | gt` (`orr`). Ours (the FAKEMATCH and
  every source variant tried, 17 of them) gives nested `fcsel`s and an `fccmp`. Rewriting our IR's inner selects as
  `select(and(lt, xor(gt, true)), 0.1, 1)` gives that bool shape on arm64 (scheduling still off, and the arm64 IR
  round trip itself isn't byte-exact: `--ir` loses an `fmsub` contraction elsewhere) and still gives armv7's bytes, so
  armv7 can't tell the two IRs apart. InstCombine turns a source `&&`/`<=` into an inverted `or(uge, gt)` select, so the
  source must keep the `and` past it (or form it late).
- **#956 PostEffects `peid()`:** arm64 agrees (the `peid()` form matches `MobileRender` there, plain spellings don't).
  `__attribute__((const))` on `peid()` breaks it on both builds (EarlyCSE merges const calls), and empty `asm`
  memory clobbers don't do it either: the original needs four separate, non-CSE-able calls before the inliner, an
  ordinary inline function whose `readnone` is only inferred later.
- **#735 `GetPlaneWeaponFiringStatus`:** with `CHaptics` stubbed (the arm64 calls are empty), the early-return form
  matches arm64 and the positive form gives `b.lo` against `b.ls` there too: the block order is in the IR, not
  armv7's. Lines 9617-9635 (19 lines) have no rows between the success return and the `GetTarget` test.
- **#811 pEnt compare:** `if (pEnt && pDriver)` duplicates the `FindPlayerVehicle` call on arm64 as well (jump
  threading), so that difference is also in the IR.

## Tools

`tools/funcdiff.py` works on arm64 objects now, but `idiff.py`/`anno.py` still hit `KeyError: '.rel.plt'`, and
funcdiff does when the object's static initializer is named after a scratch file. A scratch copy keeps its
basename; a scratch `Core/Haptics.h` next to the copy's directory (`../Core/Haptics.h`) stubs the haptics calls.

## Next

- #238: find the source that leaves `and(x < lo, x <= hi)` after InstCombine (bool locals with `&`, or a late
  SimplifyCFG `FoldBranchToCommonDest`).
- #956: an inline function natural to this clamp that leaves no code.
