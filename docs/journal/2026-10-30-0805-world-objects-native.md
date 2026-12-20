# 2026-10-30: baworobj from source, native nearly there (#30)

## Done

- Promoted `baworobj.cpp` to `src/RWMBR/SDK/world/`: 62/62 functions match and the linked library is
  byte-identical. Fixed from the draft:
  - `WorldCameraSync`: its inlined `WorldSyncCamera` rewritten with the locals of the DWARF's abstract subprogram
    (see Learned); then only one `if`/`else`'s statement order was left.
  - `RpWorldSectorForAllLights`: the directional-light loop tests `if (light)` before the callback, like the sector
    loop (`docs/symptoms/folded-null-test-keeps-removal-per-arm.md`).
  - `RwCameraForAllClumpsInFrustum`: no `sector` local (the DWARF has none); the loops read `(*frustumSectors)`,
    and each loop body has the `const RwSphere *sphere` local the DWARF lists.
  - `WorldInitCameraExt`: `cameraExt` declared before `camera` and the sync callback stored first (line table).
  - `.data`: the tie free lists' block sizes are 256 and 32 (the draft had 128 for both).
- `native.cpp` (still in `wip/`): 14 of 15. `_rpGeometryStreamBuilder::WriteStreamInfo` matched as
  `if (a && b && ... ) return true; return false;`. `_rpGeometryNativeWrite` matched with the byte bone-weight loop as an
  `if (!w3) {... * 255.0f} else {normFactor ...}` (`docs/symptoms/float-not-test-places-arms.md`) and the
  `ownsBuffer` cleanup storing `buffer = NULL` before `ownsBuffer = false` (lines 309/310).
- No FAKEMATCH. The `if (light)` test folds away, so the line table can't confirm it (it matches the sector loop's
  shape); the swapped statements in `WorldSyncCamera`'s arms are merged into selects, so it can't confirm their
  order either (`docs/symptoms/sunk-arms-statement-order.md`).

## Learned

- `tools/locals.py` shows an inlined function's locals by name only, and leaves out the ones without a location.
  The abstract subprogram (`llvm-dwarfdump --name=<mangled> --show-children`) lists all of them with lines: the
  draft of `WorldSyncCamera` had invented `pos`/`renderOrder`/`box` locals and missed `goBackToFront`, `plpPlanes`,
  `isAtomic`, `outside`, `worldSector`, `base` and `viewPointIsHigher`. With the real ones, the 8-byte frame
  difference and the spills went away at once (extended `docs/symptoms/inline-locals-without-location-not-listed.md`).
- RenderWare's `RwBBox` is `{sup, inf}`, and `RwSplitBits` has volatile integer members, which keeps the plane tests
  in memory (`[sp, #0x13c]`).
- `_rpGeometryNativeRead`'s original jump-threads `VertexAttrFormatToGL`'s switch into the size switch: four
  `emu_ArraysVertexAttrib` copies (float, byte/ubyte, short/ushort, other) with swap sizes 4, 4, 2 and 1, and the
  byte formats add a constant count of 1.

## Next

- `_rpGeometryNativeRead` (1168 bytes against 1384): see the first comment of
  `wip/RWMBR/SDK/world/pipe/p2/mbr/native.cpp`. The original has one more `OSArray::Add` growth path (the byte
  path's own `swapCounts` check), returns early through the shared epilogue and keeps much more on the stack.
  Once it matches (or is the same size, for `config/nonmatching.csv`), native.cpp moves to `src/` and #30 closes.
