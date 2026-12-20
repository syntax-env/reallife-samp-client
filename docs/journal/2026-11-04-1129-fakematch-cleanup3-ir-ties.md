# 2026-11-04: FAKEMATCH cleanup round 3, armv7-only ties from the IR

**Done:** four cleanup issues whose natural form already matched arm64, worked from the line table and the IR
(`docs/decompiling.md` §5). Two FAKEMATCHes removed (`make` identical, both changes checked against arm64 with
`GTASA_CLANG=linux tools/cc.sh --arch arm64`), two not solved.

- **#1000** `CTaskComplexUseSequence::CreateFirstSubTask` (TaskBasic.cpp): `if (m_iProgress2 != -1 & p != NULL)`. The
  original's line 6368 is one row at the condition's start for the p compare, the predicated m_iProgress2 load, its
  compare and the branch. The FAKEMATCH's `&&` put the p compare at the `&&`'s column, and the p-first `&&` lets
  Value Propagation fold p's failing edge (88 bytes). Only an un-bracketed bitwise `&` with m_iProgress2 first (or
  `m_iProgress2 != -1 ? p != NULL : false`) gives the original's rows, and it gives all 92 bytes. The earlier reading
  "p is first in the condition" came from the p compare's column, which is the branch's here.
- **#465** `GxtCharMakeUpperCase` (font.cpp): `if ((*src >= 'a') && (*src <= 'z'))` with
  `*dest = (GxtChar)(*src - 32.0f);`. The float round trip stays in the then-block until the late Float2Int pass
  makes it `zext` + `add`, so SimplifyCFG never speculates it and IfConversion gives the original's `uxtahls`. Same
  rows as the original (the test at the `&&`, the add at the `-`). `32.0` is the same code; every integer spelling
  (some 30 over three passes) misses. A signed cast in the test (`(int16)*src >= 'a'`) also matches but doesn't fit
  the test's column.
- **#1285** `GetNearestCarPassengerDoor`: not solved. The `&&` chain plus one `else { 999, 999 }` (1012 bytes)
  differs from the original mostly in the bFreeDoor normalisation (`cmp r5, #0; movne r5, #1`), which the original
  has once in the shared fail block and that form lacks entirely.
- **#1319** `PositionAnyPedOutOfCollision`: not solved. `tools/m2rorder.py` gives the same first-batch order with and
  without the copy (the difference is in the second batch's six best-position slices). In the DWARF headers
  `GetBoundBox`/`GetBoundBoxMax` return references, so line 1436 has no hidden temporary.

**Learned:**

- A line that is one row for two tests means the condition isn't an `&&` (`docs/symptoms/
  bitwise-and-test-is-one-line-table-row.md`). Check which operand starts the condition: its load takes the
  condition's column.
- Float2Int runs after the function simplification passes, so a float round trip on an integer is a way for the
  source to keep code from being speculated or folded early (`docs/symptoms/
  float-literal-keeps-a-then-block-from-speculation.md`).
- Both units are built from pieces in the arm64 build (`make ARCH=arm64` stays identical either way). Their arm64
  checks are scratch compiles compared with `llvm-objdump` (the arm64 tools still fail in elfmodel).

**Next:** #1285: a chain whose failing tests reach the join through blocks that survive until the first InstCombine.
#1319: a CVector temporary in the second SROA batch that the line table allows.
