# Collision: ProcessColModels' disk loop holds the disc in pSphere (chunk #81)

## Done

- `wip/Code/Collision/Collision.cpp`, `CCollision::ProcessColModels` (still 6240 bytes against 6340; ratio 0.556 ->
  0.604, by mnemonic 0.832 -> 0.847; the unit stays 60/61). Two fixes the DWARF asks for:
  - The location lists of `i` and `j` show four nests counting with `j` outside and `i` inside (lines 6270, 6595,
    6710, 6756): `j` has a register over the outer loop, `i` only its `=0` at each inner loop's start (LSR drops the
    inner counter's value). The draft had them the other way round. No byte change; `dwcmp --loclists` no longer
    flags `i`.
  - In the disk loop (6388), the original loads `pColDataA->m_pDiskArray` at line 6396, column 27, right before
    `float fDistanceSqr` (6397), and keeps `&m_pDiskArray[i].m_data` in a spill slot across the sphere/box loops'
    calls (`CColPoint::operator=`, the matrix products), which can't happen for a member reloaded after an opaque
    call. Column 27 at four tabs is the member of `pSphere = &pColDataA->m_pDiskArray[i];` (the function-scope
    `CColSphere *pSphere`, `[no location]` in the DWARF because only addresses derived from it survive), and the
    SetDataA calls at 6447, 6495, 6502 and 6512 have no Collision.cpp row of their own: they take
    `pSphere->m_data`. Per-call segment sizes in the disk loops now agree within 2 instructions (were +12 and +4),
    and the three distance locals' DWARF order (fCollisionDistSqr, fSuspensionDistSqr, fDistanceSqr) now agrees too.

## Learned

- The triangle sections loop's `GetNoOfColModelSections()` through branches isn't a source shape: the same inline
  if-converts (`itte mi`) in SphereVsEntity and SphereCastVsEntity, and in ProcessColModels the original's load block
  also reloads pColDataB from its spill slot, which makes it too long for the if-converter (ARM's
  `isProfitableToIfCvt`), so block placement tail-duplicates the compare instead. It follows the register allocation.
- The 6152 test: clang gives the first `&&`'s left operand that `&&`'s column, its right operand the next `&&`'s
  column and the last operand the condition's start (checked by compiling the line tab-indented). The original has A
  at column 28 and B together with the line-count load and compare all at column 58, which no spelling of
  `A == 0 && B == 0 && L == 0` gives; `B <= 0`, `A < 1` or both bring the size to 6276-6292 bytes but lay the tests
  out inline, so they stay out.
- `docs/symptoms/address-kept-across-opaque-calls-means-a-local.md`.

## Next

- `ProcessColModels`: the rest is spill code (+28 instructions, mostly `ldr`/`str` to the stack in the original):
  the original keeps pColDataB in r9 for the whole function and spills matB and colModelB, ours the reverse. The
  6152 test's shape is still open (column 58 for B and the line count suggests the two are one merged condition).
  Then the `.bss` note (gbTryDoubleSidedCollision) and the move to `src/`.
