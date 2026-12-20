# FAKEMATCH cleanup, follow-up batch N4 (vehicles)

Follow-ups on #1046, #1162 and #735. Each issue's newest comment named a next step; this pass worked from those.

## Done

- **#1046, `CBike::PreRender`: solved.** The particle flags are built as `CAutomobile::PreRender` builds them:
  `nWheelParticleFlags = 0; if (i == 0 && bDoFrontSkidSmoke == true) nWheelParticleFlags |= 4;`, then
  `if (bWheelBloody[i]) |= 1;` and `if (bMoreSkidMarks[i]) |= 2;`. The first two statements come before
  `fTyreTouchSide`. This matches, and so do the location list (`=4 r4`) and the columns: the bloody load, the `i == 0`
  compare and the `orreq` all sit at the bloody test's condition column. The OR comes from that `if`'s select, which
  ARM's ISel combines with the earlier select under the OR's location.
  - With a plain `&& bDoFrontSkidSmoke`, both conditions fold into one select of their `and` (3072 bytes, as all 24
    earlier spellings did). With `== true` (or `!= false`), they don't.
  - Placed after the wheel position, the bytes are the same but the list reads `r4 =4`.
  - The named next step was a condition holding both the bloody read and the `i == 0` test. It didn't hold: the
    `i == 0` compare's row comes from the select combine, not from the source.
- **#1162, `CStuntJumpManager::Update`: still a FAKEMATCH, now on the DWARF's `bool`.** The named next step (find what
  took `bRestore` by reference) narrowed it but didn't find it:
  - The original's compile unit has no `bool &` or `bool *` type. So it wasn't a member function of a class the unit
    describes, because class DIEs list every method's parameters.
  - Our own `bool &` helper leaves no DIE and no type either.
  - The draft is now `bool bRestore` with all four assignments through `static inline void SetRestore(bool &)`. Any
    one assignment through it is enough. `dwcmp --types --loclists --scopes` is clean.
  - Extended `docs/symptoms/bool-promoted-after-the-first-instcombine-keeps-i8-phis.md`.
- **#735, `CVehicle::GetPlaneGunsRateOfFire`: closed as undecidable.** Not "a structure other than ten cases" (without
  the 60 cases it's the right size but not the code).
  - The rules that fix the code: the first label's value is preloaded, and the pool order is the reverse of the case
    list left after `removeCase`. A chain's last cluster is the case whose block follows the compare block (the first
    case block after the switch, for the pivot's right half). Equal-valued blocks that are adjacent merge into
    `cmpne`.
  - A model of these rules accepts about 9,700 of the 10! orders. Five of its predictions were compiled and all
    matched, so the order can't be recovered.
  - No natural order (ascending, descending, the other model switches' orders) is among them. The draft uses the one
    closest to ascending (520 and 576 moved), with the rules in its comment.
  - Also from the DWARF: `iMillisecs` is an `int`, and its location list ends with the result in r0, so the result is
    assigned back to it before `return iMillisecs;` (line 9303, column 2). Line 9302's columns (conversion at 15,
    division at 36) still don't fit any spelling tried.
  - Symptom: `docs/symptoms/switch-chain-order-from-the-block-after-the-compare.md`.
- **#735, `GetPlaneWeaponFiringStatus`: not solved.** The IR before ISel (`-print-after-all`, CodeGenPrepare) shows
  the difference:
  - The FAKEMATCH form's blocks are [compare `or(ne, ult 1501)`, fail, success].
  - The positive form's are [compare `and(eq, ugt 1500)`, success, fail]. SimplifyCFG has merged the member compare
    and the delta compare into one `and`, which ISel splits again.
  - In the LLVM 5 pipeline, the only pass that puts a block right after a branch's block is JumpThreading's
    `ThreadEdge` (`NewBB->moveAfter(PredBB)`). So a threaded fail path is the lead.
  - Compiled without a match: the positive form with an `else` for the fail, and with `else if` for the `GetTarget`
    branch. Line 9636's columns (`GetTarget` at 19, its test at 14) suggest that `else if`, unconfirmed.

## Learned

- `docs/symptoms/flag-tested-with-equals-true-keeps-its-select-hoisted.md` (4.8)
- `docs/symptoms/location-list-order-places-a-codeless-statement.md` (4.11)
- `docs/symptoms/switch-chain-order-from-the-block-after-the-compare.md` (4.1)

## Next

- #1162: a free inline function or template in a header stuntjump.cpp includes, taking a `bool &` or `bool *`, that
  stores a constant.
- #735 (`GetPlaneWeaponFiringStatus`): a source shape whose fail edge JumpThreading threads, for example a later test
  the failing conditions decide.
