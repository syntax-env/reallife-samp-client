# DXTTextureSwizzler.cpp builds from src/: chunk #10 done

Chunk #10 (RWMBR/SDK/driver/mbr), a third deep-dive session after #1076 and #1082.

## Done

- `src/RWMBR/SDK/driver/mbr/DXTTextureSwizzler.cpp`: 15 of 15 (was 13 in `wip/`); with texcreate.cpp and xboxtex.cpp
  (#1082) every unit of the chunk builds from `src/`, `make` identical.
  - `dxtSwizzler_CreateUncompressedTexture16` (1260 against 1216): two real slips, not register allocation. Its
    switch had no `default`; the original's out-of-range branch goes straight to the return with 0, so unknown
    formats return NULL (leaking both buffers, as the original does). And the 4-bit DXT5 alphas are one division,
    `(6 * a0 + 1 * a1) / (7 * 16)`: the original pre-shifts and multiplies with no add fixup (a division by 112), ours
    divided by 7 and shifted. The register allocation the earlier sessions chased followed from the extra
    registers. The texture creators' tests and mallocs now use the column-supported shapes the previous session
    found (`width % 4 != 0 || height % 4 != 0`, `width * height * sizeof(T)`); they don't change the code.
  - `wrapped_glCompressedTexImage2D(RQTexture *&, ...)` (same size, the UNC format's compares): `format` is
    initialised to `TF_RGB_565` at its declaration (its location list is const 2 from the block's start) and the
    UNC switch has separate DXT5 and DXT3 cases and no default. The switch block then already reaches the join with 2,
    so SimplifyCFG can't fold the empty case blocks, SelectionDAG compares them one by one and codegen tail-merges and
    if-converts them into the original's `cmp`/`cmpne`. The DXT/ATC switches' `default: format = TF_RGB_565;` are
    left in (no code either way; the line spacing slightly favours them).
  - Moving to `src/` needed two more fixes: `dxtSwizzler_GetNativeFormat` isn't `inline` (the piece has its strong
    52-byte out-of-line copy), and both `lut` tables are plain `u4 lut[4]` as the DWARF types them (a `const` local
    table gets a `_ZZ...E3lut` symbol the original doesn't have).
- No FAKEMATCH.

## Learned

- Symptom staged: `shift-after-a-division-is-one-division.md` (4.7); `identical-case-bodies-keep-separate-compares.md`
  extended (the case blocks only stay apart when the join already has the switch block as a predecessor).
- The "new lead" on Texture16's DXT1 loop (the decoder called once before the loop, the reload at the bottom) was
  the same in ours: both peel. A look at the whole mnemonic sequence (`anno.py`, mnemonics only, `diff`) found the
  division difference that the register differences hid; worth doing before a regalloc trace.
- A branch the original takes straight to the epilogue with a constant return value (here `mov r8, #0; b ret`) is
  a `return` the draft may lack: check where every out-of-range switch branch goes.

## Next

- #10 is done once this merges. #1081 (xboxtex's guard FAKEMATCH) stays open.
