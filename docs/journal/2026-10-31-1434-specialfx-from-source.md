# specialfx.cpp from source; script8 1456 investigated

Chunk #76 (`Code/Renderer/specialfx.cpp`) and #107 (`Code/Control/script8.cpp`), deep-dive session.

## Done

- `specialfx.cpp` builds from `src/` (76/76 functions; `make` identical). The three near-misses:
  - `CBrightLights::Render` (16 bytes short, a "register allocation" miss): the case ends' statement order. With
    `TempBufferIndicesStored += N;` before `TempBufferVerticesStored += M;` SimplifyCFG sinks both increments and,
    after the index loop's unroll, the last index store into the shared tail; Green and Blue then stay in registers
    as in the original (`docs/symptoms/sunk-switch-tail-needs-matching-case-ends.md`).
  - `C3dMarkers::PlaceMarker` (28 bytes long, "layout"): two logic slips. The size code stored `fSize - fSize` (0)
    where the original stores `fSize` when the camera is 25 or more away (three stores, no `fSizeMult`: the DWARF
    has it at constant 0 throughout); and the type 2/4 branch comes before the type 1 (water) branch in the
    original's line table (3457-3469 before 3479-3490), merged into a switch on `nType`. Both size branches write
    `fSize * 0.3f` first, so SimplifyCFG hoists it before InstCombine negates the constants
    (`docs/symptoms/branch-common-product-hoisted-before-instcombine.md`).
  - `CMirrors::RenderMirrorBuffer` (same size): the MirrorIndex copy is two indices a pass (`C < 3`), which isn't a
    memcpy idiom; C's location list matches the original's exactly. The Screen loop then needs a cheaper body to be
    fully unrolled: `Screen++, pScreenDefs++` with `pScreenDefs->x1` does it (FAKEMATCH, cleanup issue #936)
    (`docs/symptoms/copy-loop-memcpy-and-outer-unroll.md`).
- Moving the unit to `src/`: `StreakVertices`' definition moved before `gpFinishFlagTex` (.bss order), the data
  globals to their DWARF lines (TrafficLights* before `CBrightLights::Init`, `Screens8Track` before the CMirrors
  members, `MirrorIndex` before `MirrorVertex`) for the `$d` order.
- `tools/split.py`: `Shadows.o`'s strings weren't written as a mergeable `.rodata.str1.1` because the float `1.0f`
  before them ends in a text byte (`"\x80?"`); text bytes now count as a string's only when a NUL comes before them.
  `specialfx.cpp`'s `"particle"` merges into Shadows' as in the original. `make` stays identical
  (`docs/source-layout.md`).

## Learned

- Two of today's "layout" and "register" misses were statement order at a case's end and a logic slip, as in the
  other deep dives: compare every store with the binary (here, which value each path stores).
- `script8.cpp` case 1456: the line table's columns put the adjustments in `X = X - 0.01` form at four tabs (col 17
  for all eight lines, so `c` and `d` are column-aligned, `d    = d    - 0.01`), and the big test's first two leaves
  at cols 31 and 57, which fits a parenthesised `(temp_float9 >= MinX) && (temp_float10 <= ...)`. But the machine
  order of the eight tests comes from LLVM, not the source: the draft's order already gives the original's test
  order, and reordering the terms to the columns changes it. Neither the `X = X - 0.01` form nor wrapping the
  adjustments and test in a block (or a redundant `if (determinant1 != 0.0f)`) changed the code: the shared fail
  block is still placed after the first test and the last test if-converted.
- The `CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>` instances in script8's object (`cbz` vs `cmp`/`beq`
  in CreateNextSubTask; ControlSubTask) belong to `TaskSeekEntity.h`, shared with other drafts: not touched.

## Next

- #107: case 1456's fail-block placement and if-conversion, and 1482's shared tail (1477 and 1482 share it in the
  original: `movw r3, #0x5c5` before the branch). No pull request for #107 from this session.
