# `CDecisionMaker` constructor and EntryInfoList draft (chunk #125)

## Source finding

- The original `_ZN14CDecisionMakerC2Ev` is a 358-byte weak function. Its DWARF identifies an inline call to
  `CDecisionMaker::SetDefault` at `PedIntelligence.h:1017`; the line table then shows a 41-iteration loop calling
  `CDecision::SetDefault`. The existing `src/Code/Peds/PedIntelligence.h` had an empty constructor, producing
  334 bytes from `script13.o`. Calling the existing inline `SetDefault()` in the constructor reproduces the original
  358 bytes. This is a source correction, without a FAKEMATCH or a function fallback.
- With NDK r15c and the repository compiler flags, `make diff` now reports 482/482 objects matching (58 functions
  still taken from the original by the existing `config/nonmatching.csv`). Before this change it was 481/482.
  Rebuilding the `wip/` drafts with and without the header edit changed the matching count from 5,752 to 5,759:
  seven gains and zero losses. `EntryInfoList.cpp` still compiles and reports 3/3 functions, 252/252 non-relocated
  bytes matching.

## Whole-library result

- `make` still fails its original-file comparison. The linked `build/libGTASA.so` SHA-256 remains
  `4d918af751110a29827af3dbeaaa1bd791554b55fe4e531617c1dc86c6e00652`, exactly the same as before the
  constructor fix; the weak constructor copy from `script13.o` does not change the kept linked copy.
  The original SHA-256 is `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
  The currently available external library inputs do not establish a byte-identical relink baseline. No complete
  `libGTASA.so` match is claimed; the EntryInfoList source remains in `wip/` under the repository's rule.
- `make compile` passes, the 549/549 source-header DWARF layout check passes, and clang-format 21.1.8 reports
  both changed source files formatted. The existing `EntryInfoList.cpp` journal records the three function
  reconstruction and the linked replacement test.
