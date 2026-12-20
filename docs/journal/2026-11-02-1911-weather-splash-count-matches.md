# Weather: AddRain's splash count matches

Closes #1226. `CWeather::AddRain` now matches at its original 1660-byte size, and all 17 functions of weather.o
match. Removed the object's final row from config/nonmatching.csv. No headers or other functions changed.

## Change

`Splash_Num` is the full splash count:

```cpp
const int32 Splash_Num = 15 + (int32)(CWeather::Rain * 2.0f);
```

The inner loop tests `j < Splash_Num`. The previous reconstruction named only `Rain * 2.0f` converted to int and
added 15 at the inner loop condition. The new expression preserves that arithmetic: the integer conversion
happens before the addition. Putting 15 inside the floating-point cast does not match.

## Evidence and optimization passes

- Original DWARF: Splash_Num is const int32, declared at line 1211, with no location. The draft incorrectly gave
  it the conversion's register and sp+0x24; those extra locations disappear with the full count initializer.
- Original line table: conversion at 1211:40, multiply at 1211:55. A diagnostic two-tab line spelled
  `const int32 Splash_Num = 15 + (int32)(CWeather::Rain*2.0f);` gives those same frontend locations. The diagnostic
  used #line to inspect locations; no directives or special whitespace are retained in src/.
- In the baseline r15c trace, the addition begins in the inner loop. After loop optimization, SimplifyCFG has
  placed it in the outer loop preheader. The following InstCombine sinks the single-use fptosi and its multiply
  from the block before the outer guard into that preheader.
- In the matching source, the addition starts beside the conversion before the guard. That InstCombine leaves
  the conversion there. It then rewrites the loop test and count to use `converted > -15` and `converted + 14`.
  Those multiple uses keep later InstCombine runs from sinking the conversion. The eventual preheader offset
  calculation does not pull the conversion with it.

Thus the original need not have an extra source use to block sinking. The named value was the addition rather
than the conversion; the optimizer later discarded that named value, consistent with its absent debug location.
Both integer-add operand orders match. The 14-based inclusive-loop probes do not, nor does only adding an
explicit cast or class qualification to the previous initializer.

## Validation

- `tools/cc.sh`, original Windows NDK r15c compiler: **17/17 functions, 10700/10700 bytes match**.
- Independently verified with the assertions-enabled r15c compiler and whole-unit `-print-after-all` traces.
- `tools/dwcmp.py --types --scopes --frame --loclists --inlined`: Splash_Num's extra frame/location entries are
  gone. The existing RoughPos location and extra inlined CVector constructor discrepancies remain; no new
  discrepancy was introduced.
- Relinked an isolated copy of an independently verified matching source-object build after grafting the new
  weather.o without any --from-piece function overrides. `cmp` confirms the **whole ARMv7 library is identical**.
  Original, baseline and rebuilt SHA-256:
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
- `tools/format.sh --check` and `git diff --check` pass. No new helper, volatile operation, assembly or FAKEMATCH
  was introduced, and no shared headers were changed.

Worktree: /tmp/gtasa-nonmatching-1226, branch codex-nonmatching-1226-weather. Scratch candidates, pass traces,
column probes, final compiler objects and relinked library remain under its ignored build/ directory. Other
agents' source trees and build outputs were read only.

The general finding is in docs/symptoms/loop-bound-offset-belongs-in-the-initializer.md.
