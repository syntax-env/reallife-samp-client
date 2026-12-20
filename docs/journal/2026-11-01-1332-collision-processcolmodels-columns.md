# Collision: ProcessColModels from the line table's columns (chunk #81)

## Done

- `wip/Code/Collision/Collision.cpp`, `CCollision::ProcessColModels` (still 6240 bytes against 6340, ratio 0.53 to
  0.56; the unit stays 60/61). Fixes the columns and location lists asked for, most without a byte change:
  - The disk loops don't build `vecTemp = vecTempColPt - centre` (the DWARF has no inlined `operator-` there): lines
    6426-6431 and 6481-6486 fit, column for column, `vecTempColPt.x -= ...centre.x; vecTempColPt.y -= ...centre.y;`
    and `R * R - vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x`, at one tab deeper than the
    statements around them in the sphere loop (a bare block there). +16 bytes, ratio up.
  - `bReturnAllCollisions && nNoOfCollisions + 1 < 32 && pieceType <= 2` (6315-6316, 6338-6339): the two loops now
    test the flag the original's way (`cbz` in the box loop, merged into the call's test in the triangle loop); see
    the symptom file. The `+ 1` spelling is unconfirmed.
  - `if (n < 31) { n++; [nExtra++;] SetDepth } else break;` (6354, 6741, 6778: the increment's column puts it one
    level deeper than the test), the disk loop's `if (n < 31) { if (bCollided) {...} }` (6547-6551),
    `bool bCollided = false;` and `bCollided = false`/`true` in the sphere-B box loop: bCollided's location list now
    has the original's six const ranges.

## Learned

- Splitting both functions at their calls and comparing the instruction counts between consecutive calls (all
  calls are in the original's order) localises a size gap quickly where the line numbers differ: here the loop
  entries around 6106-6199, the sphere-A loop's entry and the disk sphere/box loops.
- The original's source puts `if(` without a space in most places and breaks long `&&` chains with the operator
  at the start of the next line (`&&` at tabs+1); its multi-line calls put each argument on its own line one tab
  deeper.
- `docs/symptoms/count-plus-one-test-keeps-a-flag-test-on-its-own-branch.md`.

## Next

- `ProcessColModels`: the `nNoOfSphereIndicesA == 0` test (6152) on its own branch to an out-of-line block. `A < 1`
  or `B <= 0` stop the A/B fold (ratio 0.567, 6272 bytes) but lay the tests out inline, so neither is the original's
  spelling; look for what keeps B's block from folding at the first SimplifyCFG (two bonus instructions or a
  second use, as with the count test). Then the triangle sections loop's `GetNoOfColModelSections()` (branches in
  the original, if-converted in ours) and the registers.
