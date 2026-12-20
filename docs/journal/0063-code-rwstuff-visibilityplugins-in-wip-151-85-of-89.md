# 2026-10-20: Code/RwStuff VisibilityPlugins in wip (#151, 85 of 89)

**Done**

- `wip/Code/RwStuff/VisibilityPlugins.cpp` has the whole unit: 89 functions, 85 matching. It stays in `wip/`;
  the file's header lists what is left.
- Headers:
  - `VisibilityPlugins.h` is complete. Its inline `AddWeaponPedForPC`/`ResetWeaponPedsForPC` were checked against
    their copies in `CPed::Render` and `Idle`.
  - A partial `Core/Renderer.h`: `GetFadeDistMult`, `GetLowLodDistanceScale` and `RenderOneNonRoad`.
  - `RwMatrixGetRight`/`RwMatrixGetUp` and `RpAtomicGetClump`.

**Learned**

- When an add's operands come out swapped whatever the source order, Reassociate is ordering them by rank.
  `CalculateFadingAtomicAlpha` matched once the fade distance (`GetFadeDistMult() * 22.0f`) was written again in
  the final expression. Its rank then comes from the last block, and GVN merges the two copies after Reassociate.
- An `and r` kept in a register for two later tests (where we get two `tst`) is a variable holding the masked
  bits (`doorFlags` in `GetDotProductWithCameraVector`). The variable is declared where the original computes it.
- A tail that returns early in the original (`return dotProduct1 + dotProduct3 * 2.5f`), where ours merges both
  arms into a select, is an explicit `return` in that arm. The arm's value is also a separate variable.
- A stack local realigned to 16 (`bfc` on `sp`, `vst1.64 [r:128]`) for a 16-byte struct copy isn't explained by
  memcpy lowering, which stops at 8. `RwSphere sphere __attribute__((aligned(16)))` reproduces it; it is marked
  FAKEMATCH.
- `-mllvm -print-after-all -mllvm -filter-print-funcs=MANGLED` (extra flags to `tools/cc.sh`) shows which pass
  reorders what.
  - `&&` conditions are folded into one `and i1` by the first SimplifyCFG, then ordered by Reassociate's ranks.
    A call before the loads ranks lower, so its compare goes first.
  - The original tests the loaded condition first with the call's compare predicated (`itt gt; vcmpegt`), which
    still isn't reproduced (three `...HiDetailAlphaCB` functions).

**Next**

- The four functions left in `VisibilityPlugins`, or `weather.cpp` (#80) and the next chunks.
