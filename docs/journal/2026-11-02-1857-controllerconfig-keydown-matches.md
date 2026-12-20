# ControllerConfig: AffectPadFromKeyBoard matches

Closes #1200. All 58 functions in ControllerConfig.o now match; removed its last row from config/nonmatching.csv.
No shared headers were changed.

## Source change

Each keyboard key-down path now tests the key first, then handles `ProcessKeyDown == false` by assigning the
key code to the existing `RsKeyStatus ks`; the else branch calls AffectControllerStateOn_ButtonDown. Both ordinary
and optional keys use this structure. The status assignments have no emitted code, and ks remains without a
location in the DWARF. No new locals, helpers, volatile operations or assembly were introduced.

The original line table puts the key-down branches at 2079:7 and 2091:7, the start of the conditions. Nested
conditions fit those locations better than the flattened logical-AND tests. The existing ks local supplies the
key-status path. Its exact original assignments are not recoverable from instructions because they emit none;
the assignments are not what controls the OR order (omitting them in diagnostic probes gives the same code).

## Mechanism

The 396-byte function previously differed at +0x26: the inlined MobileMenu::IsActive calculation used
`orrs.w r9, r1, r0` instead of `orrs.w r9, r0, r1`. The stack count and pending-screen loads were already in the
original order. Reordering those loads in the shared helper breaks its other inlined users.

Changing the loop's two flag tests changes the first InstCombine's representation of ProcessKeyDown:

- Baseline truth tests: an i1 phi, receiving an OR of the menu's nonzero comparisons before Reassociate.
  Reassociate orders it as count first, pending screen second.
- Nested `== false` tests: an i32 phi, whose menu input around Reassociate is
  `zext(and(count == 0, pendingScreen == NULL))`. Reassociate orders that AND by rank. A later InstCombine folds
  the phi's zero comparison into its incoming values, inverting the AND and creating the required
  `or(pendingScreen != NULL, count != 0)` after Reassociate.

Thus the menu expression need not remain a diamond until after Reassociate. The old hypothesis missed the
later inversion of an already-materialized expression. Testing only the caller's initial conditions or the
shared IsActive helper does not reveal the loop-use effect.

Confirmed in full-translation-unit r15c `-print-after-all` traces. Both loop flag tests must use the negative
equality; changing just one does not match. Nested positive tests, `== true`, `!= false`, `!flag`, integer casts,
bitwise tests and combinations of initial caller conditions did not produce the same solution. No shared
implementation change is required.

## Validation

- Original Windows NDK r15c compiler: **58/58 functions, 29232/29232 bytes match** with tools/funcdiff.py.
- tools/dwcmp.py with types, scopes, frame offsets, local location lists and inlined location lists: **no
  discrepancies** for AffectPadFromKeyBoard.
- tools/format.sh --check and git diff --check pass.
- Grafted ControllerConfig.o with tools/graft.py, without --from-piece for any function, and relinked it into an
  isolated copy of a previously verified matching source-object build: **whole ARMv7 libGTASA.so byte-identical**.
  Both baseline and final libraries have SHA-256
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.

An initial diagnostic link using only original split objects for every other unit showed 71 differing bytes in
.rodata and .symtab. The unchanged baseline with its nonmatching function taken from the original reproduced
exactly that output, establishing it as an existing mixed-input relink issue rather than this source change.
The source-object graph was separately relinked and compared before substituting the new object, and both its
baseline and substituted outputs match the original. The working source, tools and inputs of other agents were
not modified.

Scratch outputs stay under this isolated worktree's build/: final-windows.o, final-debug.o, final.trace,
final.result, final.dwcmp, and relink-source/libGTASA.so. The comparison and candidate scripts are there too.
The general finding is recorded in docs/symptoms/boolean-phi-inversion-after-reassociate.md.
