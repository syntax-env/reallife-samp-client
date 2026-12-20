# 2026-11-06: script.cpp and script12 closed for intent (#1563, #1566)

**Done**

- `script.cpp` (#2340) and `script12.cpp`: cuenums the same as the original's CU, `tools/dwcmp.py -a --types
  --inlined --scopes` clean, every handler read. Bytes unchanged on armv7 and arm64.

**Learned**

- dwcmp's `calls-moved` and `calls-missing` in the script handlers were all one shape: the original goes through
  the function's local first (`pPed = GetAt(...);` then `ScriptParams[0] = pPed->GetPedType();`), or builds a
  temporary inside the call (`ClearSpaceForMissionEntity(CVector(x, y, z), ...)` with `TempCoors` declared and
  unused). The line table (`tools/lines.py --cols`) shows which.
- `dwcmp --loclists` differences were cheap to settle too, each by one compile: an index the original assigns
  through a local (`ArrayIndex = -ModelIndex;`), an initialiser at the declaration instead of an `else` (`=-1 r5`
  against `r5`), a parameter used directly instead of through `temp_float` (no location in the original), and
  `Bool bResult = nInt & (1 << nBit); UpdateCompareFlag(bResult != 0);` (the masked value in `r1`, then the
  original's `movne`). Same bytes each time; worth trying before calling a location list a hint.
- One `int32 free_index = -1, loop;` lists `loop` first in the DWARF (an unrolled loop); two declarations give the
  original's order.
