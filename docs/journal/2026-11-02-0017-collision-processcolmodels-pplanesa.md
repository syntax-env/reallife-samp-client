# Collision: ProcessColModels' pPlanesA NULL initialiser (chunk #81)

## Done

- `wip/Code/Collision/Collision.cpp`, `CCollision::ProcessColModels`: `CColTrianglePlane *pPlanesA = NULL;` takes the
  function from 6240 bytes to 6344 (the original's 6340), ratio by mnemonic 0.847 -> 0.925 (instructions only on one
  side: 323/295 -> 160/146). The unit stays 60/61 (`make compile`, clang.exe). `make` identical.
  - pPlanesA's assignment only feeds `TestSphereTriangle`'s plane argument, which DeadArgElim turns into `undef` at
    the call (the original leaves `r3` unset there too, so that's the original's code, not a slip of ours). With
    the initialiser, pPlanesA has two stores and leaves mem2reg's single-store path; the null `dbg.value` dangles
    and leaves no location, as in the original. Without the assignment, or with `= NULL` on other single-store
    locals (pColDataA/B, pPlanesB, pSphere, i/j, the disk block's inner count), nothing changes.
  - `docs/symptoms/null-initialiser-on-a-local-whose-other-store-is-dead.md`.

## Learned

- The 6152 test (`nNoOfSphereIndicesA == 0` alone, then an out-of-line `cmp; itt eq; ldrbeq; cmpeq` block at one
  column) is what ISel makes of ONE IR branch on `and(B == 0, L == 0)`: IR surgery on the optimised IR reproduces the
  original's block exactly (`docs/symptoms/out-of-line-two-test-block-is-one-and-branch.md`). Splitting the `or`
  into two plain branches doesn't (the codegen SimplifyCFG merges them again). `A == 0 && (B == 0 & L == 0)` gives the
  block, but its columns don't fit (the branch takes the condition's start, 6, not 58) and on top of the pPlanesA fix
  it costs bytes (6304, ratio 0.85), so it stays out.
- The location lists showing pColDataB "in r9" for the whole function are misleading: the original reloads it from
  sp+0x6c around the early loops and has the constant 0x2c in r9 in the disk loop. Likewise aLineRatios "in r6"
  from the function's start is an artefact of a stack parameter's `DBG_VALUE`.
- The column of 6263's merged `orr` test is 33, which with a tab and `if (` is the first `&&` after a 26-character
  term (`nNoOfTriangleIndicesB == 0`, not the draft's `nNoOfSphereIndicesB == 0`); the term order doesn't change the
  bytes (InstCombine reorders the `orr`s), so it stays as drafted (unconfirmed).
- The lines loop at 6583-6590 has its body at four tabs with no rows for 6584-6588: a bare block or a commented-out
  test in the original; no code effect.
- 6795's `for(` has no space (the `-` at column 26, the `<` at 47, `++` at 67), while 6141's `for (` has one: the
  original's spacing is mixed, so a column off by one may be the spelling of `if(`/`for(`.

## Next

- `ProcessColModels`: 4 bytes over now. The original spills the sphere-B count inside its counting loop (sp+0x54,
  as it does A's) where ours keeps it in r6, and the 6152 block (above). Then the `.bss` note
  (gbTryDoubleSidedCollision) and the move to `src/`.
