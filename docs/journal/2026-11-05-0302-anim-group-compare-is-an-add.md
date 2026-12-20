# 2026-11-05: `IsCarSlowJackRequired`'s anim group test is an add (#2053)

**Done:** the FAKEMATCH on `CCarEnterExit::IsCarSlowJackRequired` is gone. The outer `switch` is now the original's
`else if`, and `make` and `make ARCH=arm64` are identical. `tools/dwcmp.py --loclists --inlined --scopes --types` is
clean on both.

```cpp
else if (ANIM_VEH_COACH == vehicle.pHandling->AnimGroup + ANIM_VEH_STD ||
         ANIM_VEH_BUS == vehicle.pHandling->AnimGroup + ANIM_VEH_STD)
```

**Learned:**

- **The columns.** The `ldrb` takes the zext's location, the start of the expression, not the member's (as in
  PedGroup: `pVeh` at 1932:11, `ldr pHandling` at 1932:17). So `vehicle` is at 1144:31, the 18 characters of
  `ANIM_VEH_COACH == ` after `    else if(`, and it ends at column 58. ` + ANIM_VEH_STD ` fills the 16 columns up to
  the `||` at 75. A scratch copy with that text on one line gave rows at :31 and :75 on both architectures.
- **The values.** `ANIM_VEH_COACH - ANIM_VEH_STD` is 15 and `ANIM_VEH_BUS - ANIM_VEH_STD` is 16, in `AssocGroupId`
  from the DWARF. `Init_overlay.cpp` already adds the same base to the handling data's groups.
- **The trace.** EarlyCSE leaves one `add nsw i32 %conv, 88` used by both compares. The first InstCombine's
  `(add A, B) == C` fold needs `BO->hasOneUse()` (InstCombineCompares.cpp, `foldICmpBinOpEqualityWithConstant`), so
  the compares stay on `%add`, in i32. The SimplifyCFG after it merges them on i32 (`%add.off = add i32 %add, -103`),
  and the two `add`s later fold into `subs #15; cmp #1`.
- **arm64 was never a witness here.** Its DAG drops the mask, so `==` chains on i8 and i32 both match.
- **Siblings, scratch copies only:** the same compare also matches armv7 and arm64 in
  `GetNearestCarPassengerDoor` (an `if` in place of its `switch`; 74:23 and 74:67 are 44 columns apart, as here) and
  `ComputeResponseLeaderExitedCar` (`X + ANIM_VEH_STD == ANIM_VEH_COACH`, with 34 columns from the end of `X` to the
  1932:71 `||`, and the invented helpers deleted). Those two were checked by bytes (`funcdiff.py`) and by counting
  columns, not compiled with the original's spacing, and neither went through a full `make`.

**Corrected:** `docs/decompiling.md` §4.7's row now leads with the add, and the two earlier journal entries are marked.
The comment above `FirstWaitingAnimGroup` in `src/Code/Peds/PedGroup.cpp` still has the old reading; it goes with
that FAKEMATCH.

**Unconfirmed:** which of the two enumerators the source tests first, and the exact spelling of line 1144 past the
columns the rows pin down. The code doesn't depend on either.

**Next:** take the PedGroup and `GetNearestCarPassengerDoor` changes (not part of #2053).
**Corrected:** done in `docs/journal/2026-11-05-0311-anim-group-siblings.md`.
