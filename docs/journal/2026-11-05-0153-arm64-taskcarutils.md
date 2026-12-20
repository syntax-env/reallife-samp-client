# 2026-11-05: arm64, `TaskCarUtils` links (#1895)

**Done:** 39/41 to 41/41 on arm64 (armv7 stays 41/41). `TaskCarUtils.o` links byte-identical; its row is gone from
`config/nonmatching-arm64.csv`. `make` and `make ARCH=arm64` are identical. `tools/dwcmp.py --loclists --inlined` on
`IsCarSlowJackRequired` is clean on both.

- `CCarEnterExit::IsCarSlowJackRequired`: `b`'s location list in the arm64 DWARF is const 0 then const 1, ours was
  const 0. Each arm is `if (x) { b = true; }`, which also gives the six lines between the arms. That alone matched
  arm64, after earlier passes on the 15/16 path. The 15/16 arm is now an inner `switch (iDoor)` (1146:6 is the switch
  column of 1126 and 1164). `docs/symptoms/bool-local-const-0-then-1-means-if-sets-true.md`.
- `CTaskUtilityLineUpPedWithCar::ProcessPed`: `ldr w26; b` is block `X` of the boat test, moved by placement: ours
  chose it (0.0930) over the bike arm's `if.then289` (0.0623). A `!prof` sweep showed the bike test at 76% or more, the
  boat test at 18-30%, the `IsUpsideDown` test at 14-22% or (pAnim, bike) at 3:1 and 2:1 each give the original. BPI can't
  give any of these; the last is what the DAG builder gives a split `and`. The line says so too: `&&` at 2476:56 is
  where the end of `pVehicle->GetBaseVehicleType()==VEHICLE_TYPE_BIKE` falls. So the bike test comes first and `pAnim`,
  already computed, adds no code, and SimplifyCFG folds them.
  `docs/symptoms/arm64-and-with-a-test-with-no-code-splits-probabilities.md`.

The `.rodata` differences the survey saw were the jump table's entries following the code: nothing left once the two
functions match.

**FAKEMATCH:** `IsCarSlowJackRequired`'s outer `switch (vehicle.pHandling->AnimGroup)`. The line table has an `if` on
one line with the load at 1144:31 and the compare at 1144:75 (`||`, or a long constant before it), then `switch` at
1146:6. As `else if (a == 15 || a == 16)`, arm64 matches and its rows line up, but InstCombine narrows the compares to
i8 first and armv7 gets a `uxtb` (130 bytes against 128). Ranges (`>= && <=`), `(int)` casts, `|`, order, and constants
from an inline function give the same; `a - 15 < 2u` matches both, but with an extra row. The switch keeps the i32
compare and the row count. Not found: the source that gets i32 from a `||`.
**Corrected (#2053):** found, `ANIM_VEH_COACH == AnimGroup + ANIM_VEH_STD || ANIM_VEH_BUS == AnimGroup + ANIM_VEH_STD`.
The load's 1144:31 is the start of `vehicle`, not the member, so the `||` can sit at 1144:75.

**Unconfirmed:** the 1146 switch's other cases (lines 1146-1160 have room for more than `case CAR_DOOR_LF`; they'd be
empty, and no code shows them).

**Next:** nothing left for #1895.
