# 2026-11-04: arm64: CObject and CPickup packed to 4, #662 checked against arm64

**Done**
- `CObject` (`src/Code/Objects/Object.h`) was 0x200 bytes in our arm64 build against the original's 0x1f8: the arm64
  DWARF puts `m_pObjectInfo` at 0x1c4 and `m_pFire` at 0x1cc, pointers at offsets that aren't multiples of 8, so the
  class was laid out with 4-byte alignment, like `CPhone` (#1714). Wrapped it in `#pragma pack(push, 4)`; every
  member of `CObject`, `CCutsceneObject`, `CHandObject` and `CProjectile` now has the arm64 DWARF's offset (checked
  with an arm64 `-g -fstandalone-debug` probe). The derived classes aren't packed (`CHandObject::m_pTexture` at
  0x208).
- A scan of the whole arm64 DWARF for class members of pointer type at an offset that is 4 modulo 8 found one more:
  `CPickup` (`src/Code/Control/pickups.h`, 0x24 bytes, `pObject` at 0x04), packed the same way. Nothing else.
- armv7 is unchanged (`make` identical; `tools/dwarf2h.py --check-src src`: 558/558). arm64: 19142 to 19281 of
  20575 functions match; `Pools.o` and `references.o` now link from source (291 of 711 units), so
  `tools/arm64link.py --write` dropped them from `config/nonmatching-arm64.csv` (and `AudioEngine.o`, which already
  linked on `main`: the file was stale). `make ARCH=arm64` identical.
- #662 (`CRoadBlocks::CreateRoadBlockBetween2Points`): with `CObject`'s size right, the FAKEMATCH form (one loop and
  the stop test after the arms) matches arm64 whole (3340 bytes); one loop with a `break` in each arm's failure
  branch gives 3336 bytes on arm64 (the merged subtraction) and 3264 on armv7. FAKEMATCH kept.

**Learned**
- The original's vsubs in iterations 1-4 show as `0:8`: no debug location (InstCombine's `FoldPHIArgBinOpIntoPHI`
  gives the merged `fsub` none), at the top of a block, where `DwarfDebug` writes line 0 with the previous row's
  column. So they were merged by InstCombine after the full unroll, not sunk by SimplifyCFG (that would give the
  merged location of the two subtractions, `0:9`). In the natural form the fold happens in the very first
  InstCombine after mem2reg (the module pipeline's), before any loop pass.
- The original's line numbers (664 `if (aCarsFacingPlayer[Num])`, 666/679 the compares, 668/681 the subtractions,
  693 `Gap /= NumCars + 1`, braces-free `if`/`else` at 659-662) leave room for two lines in braces in each arm's
  failure branch (673-674 and 686-687; unconfirmed: a comment would do too).

**Next**
- #662: find what gives the merge phi a third input (or an `fsub` a second use) before the full unroll that is gone
  by the InstCombine after it. Ruled out: arms that branch straight to the loop header (`while (Num < 5)`, each
  success arm ending `Num++; continue;`): 3264 bytes, the same fold.
- arm64 `roadblocks.o` still misses `GenerateRoadBlockPedsForCar` (a 64-bit flag word's `orr`/`and` in the other
  order around a `csel`, +0x5ec).
