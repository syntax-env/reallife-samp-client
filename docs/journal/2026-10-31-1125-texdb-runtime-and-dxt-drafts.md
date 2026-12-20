# batexdb_runtime from source; DXT/texcreate/xboxtex drafts reshaped by the line table

Chunks #25 (RWMBR/SDK/src 5/5) and #10 (RWMBR/SDK/driver 3/3), one deep-dive session.

## Done

- `RWMBR/SDK/src/texdb/batexdb_runtime.cpp` builds from `src/` (43/43; it was 36/43), which closes #25:
  - `DeleteTextures`: `while (deletionQueue.n() && deleted < toDelete)` (the `&&` at column 27 is the first
    operand's). With it `UpdateStreaming` calls it again instead of inlining it, and both destructors match.
  - `UpdateStreaming`: `(int)storedTexels > GetMaxStorage()` (the original's `bgt`: a signed compare, a logic fix),
    `texelsToStream = (int)(...) + texelOverrun` (texelOverrun is the `+`'s second operand, column 66),
    `i >= 0 && (flush || x > 0)` in both loops, and `storedTexels` updated before the local in both.
  - `Load`: `loadedDB->loadedFormat` assigned in every branch (the merged store has no row; the `||` of the two
    caps becomes `orrs`), and `detailIndex--` once in place, with `AddZeroed(detailIndex - n() + 1)`.
  - `LoadFullTexture`: `if (!rleToken)` with the plain read first (lines 655-659 before 661-672), and droppedMip
    filled by `memcpy(&droppedMip, &cont, sizeof(...))` (line 678 at column 4) with its fields halved in place
    (`droppedMip.listing.width /= 2`), data before dataSize.
  - `SortEntries`: the reorder loop's copies are `memcpy`s (their columns), and the clean-up loop is bounded by
    `sortedArray.n()`, not `newThumbs.n()`: same count, but only the one filled before `qsort` is known to the
    compiler, and keeping it live is what spilled `this` (68 bytes of register allocation).
- #10: the three drafts follow more of the line table without matching more (DXTTextureSwizzler 11/15, texcreate
  9/10, xboxtex 3/4); each first comment says what the columns gave and what's left.

## Learned

- Symptoms staged in `docs/symptoms/`: `loop-condition-order-sets-rotation-and-inlining.md`,
  `per-branch-member-stores-merge-without-a-row.md`, `struct-copy-written-as-memcpy.md`,
  `loop-bound-from-another-array-with-the-same-count.md`, `index-adjusted-in-place.md`.
- IR surgery confirmed the DeleteTextures fix before the source did: duplicating the `n()` test into the preheader
  and the S_Inactive latch gave the original's size, so the question was only which source rotates the loop that
  far.
- `dxtSwizzler_DecodeDXTColorBlock8888`: the original never materialises the 16-bit colour (each channel masks the
  two bytes separately) and recomputes it for the compare after testing doColorCompare. LLVM 5's multi-use
  demanded-bits rule explains red (only the high byte) and blue (only the low byte), not green's split
  (`(hi << 8) & 0x700` and `(lo >> 3) & 0x1c`). **Unconfirmed** which source shape does that; IR surgery on the
  green channel would tell whether it's the only difference.
- When a column is one off, check the operand order before the spacing: DeleteTextures' column 27 first looked
  like `while(deleted < toDelete && ...` without a space, but `while (deletionQueue.n() && ...` fits it with one
  and is what matched. (Load's `else if (RQHasCap(RQC_DXT) || ...` orrs at column 32 still only fits `else if(`;
  **unconfirmed**.)

## Next

- #10: DecodeDXTColorBlock8888's green channel (then CreateUncompressedTexture32 should follow), the
  wrapped_glCompressedTexImage2D register swap, CreateUncompressedTexture16's register allocation, GetDataAsMips'
  row/column offsets into lastImage, xboxtex's row index terms (six and ten characters wide in the columns).
