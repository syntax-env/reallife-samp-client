# 2026-11-04: the last units that match and don't link on arm64 (#1758, #1873, #1877, #1926, #1927)

**Done.** The 11 units with every function matching that still didn't link alone on arm64 all link: pngpread, pngread,
pngwrite, opengllights, openglpipe, CustomBuildingPipeline, Crime, Jdapimin, jpeg, GenericGameStorage_overlap,
VehicleAnimGroupData. `tools/arm64link.py` goes from 407 to 418 of 711 with no unit lost. Ten needed only
`tools/split64.py` (read from the original alone); VehicleAnimGroupData needed only its source. `make`, `make
ARCH=arm64` and the relink from pieces stay identical.

- **VehicleAnimGroupData (source).** The 15 `.rodata` bytes are the holes of `ComputeCriticalBlendTime`'s lookup table,
  which arm64 keeps (armv7 has a `tbb`). With a bit mask over the table the holes get the switch's first case's result
  (`docs/decompiling.md` already has this for `_rwOpenGLRasterLock`), and the original's holes hold 4. Moving that case
  first breaks armv7's block order; an empty `case` first moves the last case into slot 0 and leaves the blocks alone.
  **Which value it was is unconfirmed**; the function spans lines 101-175 in the original, far more than our source, so
  there's room for it. It's the usual empty-case note, no FAKEMATCH.
- **Placeholders (openglpipe, Jdapimin).** A mapping symbol of a section whose first entry an earlier object had was
  kept in an empty `.rodata`, placed by position. That's one section standing for what the object really had, so
  openglpipe's piece had one fewer section than the unit (`.rodata.cst4` and `.cst16` against one empty `.rodata`),
  which renamed every later veneer. And an empty section's position depends on its neighbours: JDCOEFCT's `$d.0` moved 4
  bytes when `Jdapimin.o` came from source, the "one `.symtab` byte". `merged_entry` now makes the piece's section of
  that class with the entry in it, as the original object had it, so the placeholders are gone.
- **The first entry of `.rodata` (CustomBuildingPipeline, opengllights).** `_constant_pools`' `inside` set took in
  `.rodata`'s section symbol, so palquant's 1/255 at the very start was never a pool (this was #1942's fix, lost when
  #1943 replaced it).
- **"wb" (pngwrite, jpeg, GenericGameStorage_overlap).** It ends `bastream.o`'s `.rodata`, after its jump tables, too
  short for `_string_start`'s rule. `jpeg.o`'s `$d.2` sits on it. New rule: another object's mapping symbol inside a
  section marks a mergeable entry (`_foreign_marks`). Nine such symbols exist, and they also give the entry size of
  pools no load shows (`_marked_pool`: the DXT table, `.rodata.cst32`; `AdjustableHUD`'s and `Automobile`'s).
- **pngpread, pngread.** Two causes. `_string_start` ran back through `pngread.o`'s named array of chunk names, so
  `_string_length` refused the lot and its 0x8ca bytes of strings stayed plain: it stops at named data now. And
  `pngread.o`'s string section's mapping symbol points at a string in `pngpread.o`'s: in link order, so nothing flagged
  it, and the rest of `pngpread.o`'s strings fell to `pngread.o`. `_foreign_heads` is `_foreign_tails`' mirror: what
  starts a mergeable section and the object before uses is that object's.
- **Crime (and Directory's strings).** Not `Crime.o`'s bytes: the 12 zeros after its table are padding before a string
  in `.rodata.str1.16`. `printf("...\n")` becomes `puts` in LLVM, which makes a global with no alignment, so one over 16
  bytes gets the preferred 16 (`Directory.cpp`'s). It's the only call to `puts` in the library (`_aligned_strings`).

**Learned.** Compiled objects were again the fastest diagnostic: for each unit, the strings and pool entries only the
compiled object or only the piece has. The split doesn't read them. Most of the eleven turned out to be a neighbour's
piece, not the unit.

**Next.** `Directory.o` differs in `.text` only and wasn't looked at. The split's model still isn't closed (see
`2026-11-04-1557-arm64-link-only.md`). The three rules based on another object's mapping symbol change 123 pieces'
sections and no linking unit, but only units that build from source test them.

**Merge note:** `tools/split64.py` goes first in its own pull request; pull request CI runs `main`'s tools, so the ten
units' rows leave `config/nonmatching-arm64.csv` in the next one. `VehicleAnimGroupData.cpp` needs no tool change and
can go with either.

**Merge note:** the tool change goes in first, on its own, as pull request CI runs `main`'s tools. The list changes and
`VehicleAnimGroupData.cpp` follow in the next pull request. On top of #1950, this change takes the count to 437 of
711, as `OpenALSoftInt.o` links too.
