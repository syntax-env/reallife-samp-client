# rttilerd: RtTileRender's CFG and size (#26)

## Done

- `RWMBR/SDK/tool/tilerd/rttilerd.cpp` moved from `wip/` to `src/`: `RtTileDefaultArchive` matches,
  `RtTileRender` (with `_tkTileRender` and `_tkImageTileSetUpGlobals` inlined) is now the original's size (1292 bytes)
  and the same code but for one spill reload, so it's in `config/nonmatching.csv`. `make` is identical.
- The jump-threaded rasWidth/rasHeight failure (past `if (tileCamera)`): the line table puts `tileCamera`'s first
  dereference (line 365) one indent deeper than `RwCameraCreate` (343-359, four spaces) after five lines without
  code, so the original has a block there on something the compiler proves true. `if (camera)` gives the original's
  CFG (and with it the register choice: rwProjection in r11, tileCamera spilled); the condition is a guess
  (FAKEMATCH, cleanup issue).
- `_tkImageTileSetUpGlobals`: the header's swap loop runs upward (the DWARF's `i` ends at 8) and the magic number is
  stored after it (line 236 against the loop's 230), already big-endian; that fixed the header stores' order.
- `tmpWindow.y = newWindow.y; newWindow.x *= 2.0f; newWindow.y *= 2.0f;` (lines 502-505: the load at column 33 is
  `newWindow.y`'s member, the `vadd`s carry the `*=` columns) fixed two stores' order.
- From the DWARF's location lists: the wip's `imageXProgress`/`imageYProgress` were `newOffset.x`/`.y`, and its
  `invTileScaleX/Y` were `imageXProgress`/`imageYProgress`; the line table's columns agree
  (`newOffset.y = -(oldWindow.y - (newWindow.y * 0.5f));`, `imageXProgress -= (newWindow.x * 0.5f);`,
  `newOffset.y += newWindow.y;`). The cleanup is flat as the line table has it (lines 640-650: `if (x)` at four
  spaces, the destroy at eight), with the pointers set to NULL first.
- Moving the unit to `src/` showed a difference `funcdiff` can't: both `memset`s called `__aeabi_memclr4`
  (`RwInt32 *imageBuffer`) where the original calls `__aeabi_memclr`; casting to `void *` fixed it.

## Learned

- LazyValueInfo proves a pointer non-null from a dereference only when the pointer comes from another block
  (`docs/symptoms/null-test-threaded-past-only-with-a-block-between-call-and-dereference.md`).
- Relocation targets aren't compared by `funcdiff.py`; an aligned memset helper only shows at the link
  (`docs/symptoms/memclr4-instead-of-memclr.md`).

## Left

- `RtTileRender`'s one difference: the original reloads `tileScaleX` (`ldr r0, [sp, #0x14]`) between the `cmp` and
  the `beq` that leaves the tile loops when `archiveCallBack` fails; ours reloads it at the start of the loop latch
  (greedy spills the value and reloads before each use, so the test becomes a `cbz`). Not moved by: declaration
  orders (lines 299, 303, 306), the loop exits (`break`, `goto`, `result` in either loop's condition, `nX` checks),
  the archive and window tests' forms (`== NULL`, if/else, nested, inverted), `__builtin_expect` either way. The
  reload before the terminator looks like SplitKit's enter-at-end of a block, which the bundle's frequencies
  shouldn't choose here, so something upstream (block frequencies or another value's allocation) differs.
- The `if (camera)` guard's real condition.
