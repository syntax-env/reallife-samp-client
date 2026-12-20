# 2026-11-02: nonmatching sweep 13 (Stats, OSWrapperInt)

**Done:** three of the seven rows in scope match and leave `config/nonmatching.csv`; Stats.o and OSWrapperInt.o
have no rows left (#1274 and #1271). `make` is identical.

- `CStats::ConstructStatLine` (11920 bytes): FindLeastFavoriteRadioStation's loop starts at 1, not 2. The DWARF's
  inlined `i` has the constants 1 and 2 and LeastFavouriteStation is a single const 1; ours had 2 and 3 and a
  location list. The first iteration compares List[1] with itself and folds away, so the helper's own code doesn't
  change, but inlined into case 327 the 2-based loop moved the AudioEngine GOT address's `add r0, pc` two
  instructions later (the row's note). The hint was a line-0 row on a reload in ours (a location-list label) where the
  original continues the helper's line. Both Find loops' counters are a plain `int` (`DW_OP_consts`; the `Int32`
  typedef gives `DW_OP_constu`), and case 329's `lwt` counts from 1 (`DW_AT_const_value` 1), with no code change.
- `NvFOpen`: the original loads ReadApkAsZip before the appPrefix arm's sprintf. Moving our IR's load above the call
  matched, so the load must come from the entry block (InstCombine sinks it to the arm's start): `if (ReadApkAsZip)
  checkAPK = false;` before the first `if`, and the APK test reads `appPrefix && checkAPK && !userOnly`. The
  original's lines 59-61 have no rows, which fits. NvAPKOpen got the DWARF's `newPath`/`file` locals and
  FindFileName an `int i` against `n()` (no code change).
- `NVThreadGetCurrentJNIEnv` (not counted): `if (error || !env)`. With `env == NULL` the merged `||` branch has the
  error block as its true successor; `!env`'s `xor` makes InstCombine swap them, and ISel's reverse post-order then
  creates the error block's string before the setspecific block's GOT entry, as in the original's pool. The local
  is `error` (DWARF).

**Learned:** symptom files `inlined-loop-start-moves-post-ra-scheduling.md` (4.11),
`global-read-early-sinks-above-a-call.md` (4.3) and `not-pointer-swaps-the-branch-successors.md` (4.1).
`tools/dwcmp.py --loclists` compares a function's own locals only: an inlined helper's locals show on its
out-of-line copy (FindLeastFavoriteRadioStation's did). LLVM 5's `.ll` parser rejects `nnan ninf` on non-float
calls that `-emit-llvm` writes; strip them before compiling an edited `.ll`.

**Not changed** (rows stay, issues not claimed): Weapon.cpp's FireInstantHitFromCar and FireProjectile, TaskAttack.cpp's
CTaskSimpleFight::ProcessPed and CTaskSimpleGangDriveBy::ProcessPed. FireProjectile's inlined `operator-` at both
`vecDirn = (pTargetEnt ? ... : *pTargetPosn) - vecStart` sites has no parameter locations in the original (ours: v1
and v2); a `CVector(...)` temporary for the `?:` drops v1 but not v2, and the reload placement doesn't change. The
original's lines put that `?:` on several lines (2139-2142). The other three showed no DWARF or location-list
difference.

**Next:** the remaining rows' notes stand.
