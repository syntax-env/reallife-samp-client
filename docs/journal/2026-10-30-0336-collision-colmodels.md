# 2026-10-30: Collision.cpp, all functions drafted (#81)

## Done

- `wip/Code/Collision/Collision.cpp` has all 61 functions drafted; 58 match (was 54 of 59).
- `ProcessSphereTriangle` drafted and matches (1284 bytes). It projects the centre onto two axes in the triangle's
  plane, counts the edges it's inside of, and switches on the count (3: the plane; 2: the nearest edge; 1: the
  nearest vertex). The only fix was `SetSurfaceTypeB` before `SetPieceTypeB`.
- `ProcessColModels` drafted (6240 bytes against 6340, ratio 0.53). All its calls come in the original's order, so
  the logic should be right; what's left is registers, spills and two condition shapes (the file's first comment).
- `CalculateColPointInsideBox` matches with the DWARF's shape (`if`/`else` per normal sign, `(max + min) / 2.0f`),
  and ours doesn't inline it any more (nor does the original): the `noinline` FAKEMATCH is gone (closes #622). `ProcessSphereBox`
  still matches.
- `ProcessLineBox` matches (lerp written `(end - start) * fRatio + start`), `SphereCastVsEntity` matches (the
  double-sided call is the last operand of the `&&`).

## Learned

- The previous draft of `CalculateColPointInsideBox` didn't follow its DWARF at all (other locals, `?:`); reading the
  DWARF first would have saved a session. `tools/locals.py` printed "no DWARF" for it; `llvm-dwarfdump --name`
  showed it fine. **Unconfirmed** why; check `locals.py` on a function whose first parameter has a location list.
- Line-table columns decided three functions here. The original file is tab-indented and mixes `if (` and `if(`;
  compute the expected column of each operator and compare (symptoms `lerp-written-delta-first.md`,
  `call-as-last-operand-of-and-tests-cmp-1.md`, `sign-select-per-case-raises-inline-cost.md`).
- `TestLineBox_DW`'s z operand order doesn't follow the source: ours keeps `r * rd.z` in the IR whichever way it's
  written (Reassociate's operand ranks), while `rd.y * r` stays. Not solved.

## Next

- `ProcessColModels`: start from the first comment's notes (6152 and 6315 condition shapes, the bigger frame). Its
  line table has columns for every statement; `tools/lines.py` against ours needs the source on the same lines to be
  useful.
- `CameraConeCastVsWorldCollision`: registers only (pA in `sl` in the original).
- Once those match, move the unit to `src/` and mind the `.bss` order of `gbTryDoubleSidedCollision`.
