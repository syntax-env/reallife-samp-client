# 2026-11-02: Collision: ProcessColModels' early-out tests in the line table's order (chunk #81)

## Done

- `wip/Code/Collision/Collision.cpp`, `CCollision::ProcessColModels`, three conditions put in the order the line
  table's columns give:
  - line 6152: `nNoOfSphereIndicesA == 0 && pColDataA->m_nNoOfLines == 0 && nNoOfSphereIndicesB == 0` (was
    `A, B, L`). The columns fit exactly with the original's spelling `if(A==0 && L==0 && B==0)`: the A branch at 28
    (the first `&&`), the out-of-line B/L block at 58 (the second). The code at that test is now the original's: A
    tested on its own, then `cmp B; itt eq; ldrbeq L; cmpeq` out of line. This resolves the open question in
    `docs/decompiling.md` §4.2 (that row is updated).
  - line 6158: `pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks > 0`: the disk loop's guard is on the `if`'s
    line at the condition's start (column 5), the m_nNoOfDisks load at 49. Same code; only the line table changes
    (`docs/symptoms/loop-guard-at-the-enclosing-ifs-column.md`).
  - line 6263: nNoOfTriangleIndicesB first (the merged test is at column 33, the `&&` after a 26-character term).
    Same code.
- The unit stays 60/61 (`make compile`, clang.exe). ProcessColModels goes from 6344 bytes (ratio 0.925 by mnemonic)
  to 6304 (0.851): with the right test order, the allocation of the whole function moves away from the original's.
  The old order merged A and B into an `orrs` the original doesn't have, and its near size was a coincidence of the
  allocation, not a sign of the right source.

## Learned

- FoldBranchToCommonDest decides which two of three `&&` tests become one `and`: with `A, L, B` (L a load through a
  pointer), B's block holds only a compare and merges into L's (`and(B == 0, L == 0)`, B's compare first in the
  final IR and in the code), and that block can't merge into A's because the load isn't safe to speculate. With
  `A, B, L`, B merges into A's (InstCombine then makes `orr`) and L stays alone.
- The rest of the gap is register allocation: the DWARF matches (`tools/dwcmp.py -v` reports nothing), and the
  location lists and frame (`--loclists --frame`) show the differences: the original keeps pColDataB in r9 through
  the first loops and spills colModelB and matB (sp+0x64, sp+0x60) at once, where ours spills pColDataB at its
  definition; the original spills both sphere counts inside their counting loops (ours only A's), keeps
  nNoOfDiskIndicesB in r10 in the disk loop (ours spills it) and j in registers in the 6270 nest (ours: sp+0x68).
  The greedy trace (`-debug-only=regalloc`) shows the long-lived values (colModelB, matB, pColDataA/B) evicting each
  other through dozens of rounds, so any small change moves the whole function (other spellings tried on top:
  `nNoOfCollisions < 31` 6292/0.859, no `pPlanesA = NULL` 6292/0.852, `pSphere = NULL`, `pPlanesB = NULL`, no change).
- A column-normalising comparison (ours at 4 spaces against the original's tabs, taking the nesting as ours) finds
  no other statement whose operands are out of order; the remaining column differences are `if(` against `if (`
  and clang-format's line breaks.

## Next

- ProcessColModels: the allocation. Something the DWARF doesn't show changes the spill weights of the function's
  long-lived values (pColDataA/B, colModelB, matB); compare the block frequencies (`-debug-only=block-freq`) of
  ours against what the original's layout implies (its zero-disk edge block at +0xbee is placed far out of line,
  ours inline: a branch probability that differs).
- Then the `.bss` order (gbTryDoubleSidedCollision before SphereCastVsEntity) and the move to `src/` once
  ProcessColModels has the original's size (6340) for `config/nonmatching.csv`.
