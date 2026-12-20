# FAKEMATCH cleanup round 3: font, fxLoad, streaming

## Done

- #669 `CFont::GetCharacterSize`: the Japanese branch is now a macro, `JAPANESE_CHAR_WIDTH` (the name and text are
  ours). The original's line table gives the whole branch one row (696:60), the call included, and only a macro
  expansion does that. The two statements' order (call, then scale, then edge) matches both armv7 (344) and arm64
  (764). Every single-expression form misses on both builds. FAKEMATCH removed.
- #372 `FxManager_c::LoadFxProject`: still a FAKEMATCH, but arm64 now shows the original's spelling. Every store is
  `sext(len + k)` (`lsl/add/asr`), `'P'` included, so the pointer arithmetic the armv7 match needs isn't the source.
  All seven indexed give arm64's instructions in another schedule. Comment updated.
- #1381 `CompareRequest`, #465 `GxtCharMakeUpperCase`, #865 `CFont::PrintChar`: not solved; mechanisms in their
  `Released.` comments and the symptom files.

## Learned

- `||` chains only build left-nested `or` trees (FoldBranchToCommonDest with one bonus instruction), and Reassociate
  breaks rank ties by its leaf order, the root's direct leaf first (`docs/symptoms/or-chain-tie-reassociate-leaf-order.md`).
  `CompareRequest`'s line table backs `||`. The `|` form puts the branch at the condition's start.
- A range test's then-block is speculated into a select unless InstCombine could sink the store's `zext` into it
  first. That depends on whether the test is one block (`&`) or two (`&&`). On arm64 zext is free and every form
  becomes a `csel`, so arm64 can't help there (`docs/symptoms/range-test-zext-placement-decides-speculation.md`).
- arm64 tells an `int` index from pointer arithmetic (`docs/symptoms/arm64-index-arithmetic-shows-int-index.md`).
- `PrintChar` on arm64: with `h` before `GetJIndex`, the only difference left is a `RenderState.ScaleX` load the
  original makes before `GLOBAL_FONT_SCALE`'s. The missing pre-`GetJIndex` instructions are probably the width term,
  not `h`.
- `tools/funcdiff.py` (and `idiff.py`/`anno.py`) on `lib/arm64-v8a` fail in elfmodel (`KeyError: '.rel.plt'`) when the
  object has a static initializer. Renaming `_GLOBAL__sub_I_*` with `llvm-objcopy --redefine-sym` works around it.

## Next

- #1381: a source where B's compare ranks above D's in Reassociate.
- #465: a then-block value EarlyCSE can't share with an `&&` condition's.
- #372: the arm64 indexed form's store chains (`-debug-only=dagcombine`).
- #865: a ScaleX/width expression before line 937 (see the issue).
