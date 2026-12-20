# DXTTextureSwizzler 11 -> 13/15: the 8888 decoder and the 32-bit texture creator match

Chunk #10 (RWMBR/SDK/driver, the three mbr drafts), one deep-dive session with the assertions build of the compiler.

## Done

- `wip/RWMBR/SDK/driver/mbr/DXTTextureSwizzler.cpp`: 13 of 15 (was 11).
  - `From16To32`'s green channel is three terms, `(src & 0x0700) >> 3 | (src & 0x00E0) >> 3 | (src & 0x0700) >> 9`:
    line 259's columns (19, 35, 58, 64, 100) fit it exactly. A mask per byte lets InstCombine split the 16-bit colour
    into its bytes, as the original does; `dxtSwizzler_DecodeDXTColorBlock8888` went from 420 to the original's 466
    bytes, and `dxtSwizzler_CreateUncompressedTexture32` (which inlines it twice) from 1362 to 1900.
  - `DecodeDXTColorBlock8888` matched with colorTable[3] written `(2 * c1 + c0) / 3` per channel (line 299's column 9
    is the doubled colorTable[1] term, as line 295's is colorTable[2]'s doubled colorTable[0]); the old order only
    differed in registers (a parameter spilled, an `lsr` moved by the post-RA scheduler).
  - `CreateUncompressedTexture32` matched with the DXT3 alpha multiplier at its DWARF value, `alphaMult = 0x11000000`,
    and no `<< 24` (a multiply the DAG expands to `add`; `(x * 0x11) << 24` gave `orr`).
- `wip/RWMBR/SDK/driver/mbr/xboxtex.cpp`: still 3 of 4, `DecodeDXTColorBlock` 938 -> 932 (original 874). Its colour
  mixes now read colorTable[0]/[1] through masks (`(colorTable[0] & 0x0000FF00) >> 8`, `1 *` coefficients): the
  original's mixes reuse the colorTable computation's channel ands, and lines 112-113's columns fit. The colour
  section is now the original's but for registers; the rest is GVN's scalar PRE (below).
- `texcreate.cpp` unchanged (9/10, `GetDataAsMips` 706 against 720).

## Learned

- Symptoms staged: `two-byte-value-masked-per-byte.md`, `multiplier-constant-with-the-shift-folded-in.md`,
  `doubled-term-first-in-a-colour-mix.md`, and a paragraph added to `hoisted-field-address-from-gvn-pre.md`.
- The xboxtex decoder's extra addresses are GVN scalar PRE of GEPs: the shared OR section's `dxtBlock[4..7]` and
  `pixels + pitch * k` are available in the 3-colour arm (the alpha stores) only, so GVN inserts them in the 4-colour
  arm and joins them with phis that CodeGenPrepare can't sink. `-mllvm -enable-pre=false` (diagnostic only) gives
  872 bytes against 874. The source shape that avoids it is **unconfirmed** (PRE skips a value missing in more than
  one predecessor or available in none; check the original's CFG around the OR section).
- `dxtSwizzler_CreateUncompressedTexture16`'s 44 bytes are register allocation around the `(width | height) & 3`
  block: the original spills pitch (sp+0x50, in both arms) and `width * 2` (sp+0xc); both `Max` calls are inlined at
  line 551, none on a pitch line. Statement orders and one-expression mallocs tried change nothing.

## Next

- #10: `CreateUncompressedTexture16`'s register allocation (the only size difference left in DXTTextureSwizzler;
  `wrapped_glCompressedTexImage2D` is the original's size), xboxtex's PRE (what in the original keeps the OR
  section's GEPs from being partially redundant), `GetDataAsMips`' lastImage offsets.
