# 2026-11-05: baintogl, texcreate and MemoryHeap, three FAKEMATCHes gone (#2013)

**Done:** all three workarounds are out, with nothing in their place, and both builds are identical.

- `CMemoryHeap::MoveMemory(void *, void **, int32)`: `pNewBlock->RemoveHeapFreeBlock();` is the plain inlined call
  again. `pNewMem` takes its value before it, at its declaration (line 981), not just before the `memcpy`.
- `ReadTextureDataRaster`: the test is `curWidth == 1 && curHeight == 1`, and the two halving lines are if/else, not
  ternaries.
- `_rwOpenGLRasterUnlock`: all three store indices are `(y * nextWidth + x) * 3`, the right-hand sides are masks
  (`(newColor & 0xFF00) >> 8`), and the RGB `srcPixel` is `((y * 2) * lastWidth + x * 2) * 3`.

**Learned:**

- `MoveMemory` never needed its loads moved in the IR. With the fix the IR still has `m_pPrevFreeBlock` first; what
  changed is the list scheduler's queue (`-debug-only=pre-RA-sched`). `pNewMem`'s value is `pNewBlock + 1`, the address
  arm64's pre-indexed `ldr x10, [x23, #0x18]!` writes back, and it's used outside the block (the `return`), so it has a
  `CopyToReg` with no chain. Computed early, that copy keeps a low IR order: the pre-indexed load (one of the copy's
  operands) can't be picked until it is, and the bottom-up scheduler takes the `m_pPrevFreeBlock` load first, which
  puts it after in the code. The other copies have no such early copy. The machine scheduler can't undo this:
  AArch64's pre-indexed load has no memory operand, so it's a barrier there.
- `srcPixel` has no rows of its own, and the mix of store indices was protecting it. In the mix `x * 3` had a second
  use (the first store), which stops Reassociate rewriting `srcPixel`; alone it becomes `(x + y * lastWidth) * 6` and
  LSR takes another solution on armv7. The source's real shape does the same job with no help from the store.
- Counting columns settled the rest. In `_rwOpenGLRasterUnlock`: `=` at 913:38 and 914:42 leaves 22 characters of
  index, which `(y * nextWidth + x) * 3` is and the old `y * nextWidth * 3 + x * 3` (25) isn't. `>>` at 914:64 and 915:66
  is one and three columns past `(RwUInt8)(newColor >> ...)`, and exactly where `(newColor & 0xFF00) >> 8` and
  `(newColor & 0xFF0000) >> 16` put it. In `ReadTextureDataRaster`: 543:16 and 543:42 (544:15 and 544:39) fit
  `if (curHeight>2) curHeight = curHeight >> 1;`, `>` and `>>` on one line.
- The loads in the same function are tightly spelled in the original (`data[srcPixel+stride+3]` fits 907's columns). The
  clang-formatted source can't show that.

**What the evidence covers:**

- `MoveMemory`: required for the bytes is `pNewMem`'s value computed before `RemoveHeapFreeBlock` (computed after it,
  the two loads come out swapped). **Unconfirmed:** which line. It leaves no row and `pNewMem`'s location list is the
  same either way, so it could be an assignment on a line between 981 and 989. The declaration is the simplest fit, and
  the locals above it are all initialised at theirs.
- `ReadTextureDataRaster`: the bytes need at least one of the two halving lines as an if/else (both ternaries: 0.930 on
  arm64; either one alone gives 1.000). The columns put both in that shape. The `else` arms are **unconfirmed**: no row
  shows them, and `x = 1` is what the `csinc` does. I didn't trace why the if/else helps, so the old comment's
  explanation (SimplifyCFG and `curMip++`) is neither confirmed nor refuted.
- **Unconfirmed:** the `&&` is at 542:22 in the original, 21 in `if (curWidth == 1 && curHeight == 1)`. One more
  character stands before it (`1U`, say), with no effect on the code. To check, find a text that gives 22 and the
  same bytes; nothing here tells the candidates apart.
- `_rwOpenGLRasterUnlock`: the masks rest on the columns alone, since `(RwUInt8)(newColor >> 8)` gives the same bytes.
  The first store's right-hand side (`newColor & 0xFF`) has no column and is by analogy; seven other spellings made no
  difference (tried before `srcPixel` was fixed; with it, only this one and `(RwUInt8)(newColor)`, which give the same
  bytes).
- **Unconfirmed:** `srcPixel`'s exact text. It has no rows. Ten spellings gave both originals and each writes `y * 2`
  or `y * 6` before `lastWidth`; twenty didn't, including every form through `stride` and every `y * lastWidth` first.
  This one is the RGBA branch's `(y * 2) * lastWidth + x * 2` times 3, as the stores are its `y * nextWidth + x` times 3.
- Left as they were, none affects the bytes (`tools/dwcmp.py`): `ReadTextureDataRaster`'s missing `compressedFormat`
  local and `destFormat`'s `=2` first location, `_rwOpenGLRasterUnlock`'s missing `starty`, `endy` and `srcPixels`.

**Ruled out on the way:**

- `srcPixel` through `stride`: `(y * stride + x * 3) * 2` fails both builds; `(y * 2) * stride + x * 6` too.
- The store index's operand order: of 128 spellings (`3 * (...)`, `(x + ...)`, `nextWidth * y`, `1 + ...`) none did
  better on armv7 than the plain one, 0.564 (run before `srcPixel` was fixed; that Reassociate normalises them is my
  reading, not traced).

**Next:** `docs/symptoms/` has the three patterns. In a FAKEMATCH, it's worth asking what the workaround protects in
*another* statement: both `MoveMemory`'s and `_rwOpenGLRasterUnlock`'s real difference was in a statement next to the
one that carried the workaround. `texcreate.cpp`'s D3D9 reader has the same halving as ternaries and matches as it is;
its columns weren't checked.
