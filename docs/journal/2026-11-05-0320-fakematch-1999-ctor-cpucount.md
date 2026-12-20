# 2026-11-05: CCollisionData's initialiser list and cpuCount's folded test (#1999)

**Done:** both FAKEMATCHes of #1999 are gone, with no workaround in their place. `make` and `make ARCH=arm64` are
identical to the originals; `config/nonmatching.csv` and `config/nonmatching-arm64.csv` are unchanged.

- `CCollisionData::CCollisionData` has an empty body and a member-initializer list.
- `nvGetSystemCapabilities` declares `int cpuCount = 0;` just before the `present` block, assigns it in the block
  (`1 + atoi(findstr + 2)` and its clamp in one arm, 1 in the other) and stores it after the block, under
  `if (cpuCount > 0)`.

**Learned:**

- The constructor's last rows said it: `{` on 48 (arm64's prologue row) and `}` on 49, an empty body, with 23 as the
  declaration line. Lines 25-36 are initialisers, in another order than the members', so the "bitfields before the
  pointers against the line table" was never a contradiction: the list runs in declaration order. All the rows match at
  the original's line numbers on both builds (checked on a scratch copy padded to them).
- A MemCpyOpt memset carries its run's second store's line (28 `m_nNoOfBoxes`, 29 `m_pBoxArray`), not the first's; the
  first's (`m_pSphereArray`, 25) shows only on the start pointer's `add`.
- `cpuCount`: three clues had one cause. Its list is `=0` from the declaration, `r0` from the `1 +`, nothing after the
  join; the `cmp` and `movgt`/`csinc` have no row; the store has one. The clamp in the arm alone gives the bytes (and
  the `=0`) but a row on the `cmp`. An `else` arm's branch has no location (`EmitIfStmt`), which was a false lead; the
  location-less branch is `JumpThreadingPass::TryToUnfoldSelect`'s, and it erases the select with its `dbg.value`. It
  only runs when LVI can't decide the test at the branch, so a `0` has to reach it: the test is after the outer `if`,
  which is why `cpuCount` is at function scope and starts at 0. `select.unfold` shows in the first Jump Threading dump,
  and the select SimplifyCFG rebuilds has no `!dbg`.
- 401:19 and 401:17 are `atoi` and the `+`: `cpuCount = 1 + atoi(...)`, not `atoi(...) + 1`, at depth 3.

**What the evidence covers:**

- Required on both builds, for the location list and the rows: the clamp in the same arm as `atoi`, `cpuCount = 0` at
  the declaration, the test after the outer `if`. The clamp after the inner join gives the bytes but an extra empty
  `r4` entry.
- **Unconfirmed:** the arms' order; the clamp's spelling (`?:`, `if (cpuCount < 1)`, `if (cpuCount <= 0)`); the test's
  (`> 0`, `!= 0`, plain `cpuCount`). Each one tried gives the same bytes and list (not every combination was tried). The select's rows are gone,
  so to check any further you'd need something else that depends on them.
- **Unconfirmed:** the initialisers' lines other than 25, 28, 29, 34 and 36, including `m_nNoOfSpheres`, and what's on
  41-47. The rest of the list's order is a guess (count beside array, as in `RemoveCollisionVolumes`); no row depends
  on it.
- **Not explained for sure:** the store's `=` at 408:29. At depth 2 it would be at 26. `s` at column 6 fits `\tif (`,
  but an assignment inside that `if` stores on the skipped path too, which the original doesn't, so it's most likely a
  tab and 4 spaces under a depth-1 `if`. Nothing in the code depends on it.

**Ruled out:** on both builds, clamps at the join after `phi(0, x)` (ternary, `if`, swapped operands, stores in the
clamp's arms: 2536-2544 bytes, mismatch), `cpuCount = 1` before the `if` (adds a `=1` entry; tried with the test inside the block), `> 0` inside the block
(LVI decides it: the select keeps its row), and the clamp as an `if` at the inner join (2540).

**Left, not part of this issue:** `tools/dwcmp.py --loclists` still flags `offs` (280): the original has it in `r0`
around each of the five `strstr` tests, ours declares it unused, so the tests are likely `offs = strstr(...); if (offs)`.
`--inlined` also shows `findDataNextToken`'s `s`, `data` and `outstr` in other registers than the original's. Neither
is marked or changes the code; neither was tried.

**Next:** #1999 can close once this merges.
