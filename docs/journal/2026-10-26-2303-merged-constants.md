# Constants ld merged across objects

## Done

- `tools/split.py` writes the original's 16-byte constant pools so that a compiled unit's constants merge into them
  as in the original (`docs/source-layout.md`, "Constant pools"):
  - a pool followed by alignment padding keeps only its constants;
  - a pool may hold a named table as an entry where another object's code addresses a constant in the range;
  - a pool of small integers is 4-aligned (clang's alignment for an integer table), the others 8-aligned.
  The relink stays byte-identical.
- `RWMBR/SDK/gl2toes2/EmuRenderTarget.cpp` and `RWMBR/SDK/rq/es2/RQES2ATCConversion.cpp` moved from `wip/` to `src/`;
  `make` is identical with both.

## Learned

- ld's merging of non-string `SHF_MERGE` sections keeps each unique entry in the first input section that has it, at
  that section's place; later sections keep only their new entries. So `EmuRenderTarget.o`'s pool shrank to
  `{1, 1, 1, 1}`, its `{0, 0, 0, 1}` resolving to `barstate.o`'s.
- `barstate.o`'s `static const` table `cModes` was in its `.rodata.cst16` with the `{0, 0, 0, 1}`: one `$d` for both.
  Cutting the range into `.rodata` and `.rodata.cst16` relinked identical code but one `$d` too many.
- `RQES2ATCConversion.cpp`'s `lut` is a plain `u4[4]` in the DWARF; written `const`, clang names the constant
  `_ZZL28dxtSwizzler_DXTbitstoATCbitsjE3lut` (a symbol the original lacks), plain it's an unnamed `.L` constant.
  Its 8-alignment problem (`wip/` comment) was the split writing `DXTTextureSwizzler.o`'s table 8-aligned.
- `emu_ShutdownAltRenderTarget` deletes `shadowResolveShader` and never `blurShader` (an original bug). funcdiff
  masks relocations, so only `make` showed it; the earlier `wip/` comment missed it.

## Next

- Other units whose 16-byte constants were merged into another object's will show `.rodata` growing by 16 bytes;
  `docs/symptoms/merged-constant-table-alignment.md` says what to check.
