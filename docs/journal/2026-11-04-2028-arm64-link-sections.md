# 2026-11-04: arm64, the sections behind two units that match but don't link

**Done:** `rtpng.o` and `batexdb_runtime.o` link from source. Both had a piece with one section fewer than the compiled
object, both fixed in `tools/split64.py`. The list removals land after the tool change (CI runs main's tools).

- The reading in the task holds: with main's `split64.py`, grafting either unit alone leaves `.text` (18 bytes),
  `.symtab` and `.strtab` different, and 26 of the 27 `e843419@` veneers have other names.
- `rtpng.o`: `"1.6.34"` is in `pngwrite.o`'s strings, and `$d.2` points there. A piece with any plain `.rodata` wrote
  such a symbol relative to it at a negative offset, so the object had no string section. `merged_entry` only ran for
  pieces with no plain section; it now goes first, for all of them. 190 pieces changed.
- `batexdb_runtime.o`: `$d.4` starts an 8-byte `.rodata.cst8` the code only takes the address of, so it read as plain
  and `_join_pools` took its two floats for entries of the `.rodata.cst4` before. It no longer joins across one of the
  object's own marks. The section stays plain `.rodata` in the piece: the bytes and the count are right, the class
  isn't (a later compiled object with those 8 bytes wouldn't merge with it, and the relink couldn't show that).
- Those extra sections put objects 68 to 177 two over what the veneers allow, and the fallback sent `MPG123.o` plain,
  which unmerged its `generic`. The two over were real: `rtcharse.o` (a mark inside `charSetBits`, which starts with a
  fill: `_join_fills`) and `pngerror.o` (`digits` and `valid_parameters`, local arrays opening its string section:
  `_named_strings`). With both, no object goes plain. Should it happen again, nothing merges into a plain object
  (`Builder.plain`).

**Learned:**

- `plan_counts` hides a missing section: it takes an estimate's excess from the object with the most room, down to
  what the piece has, so a piece one short looks fine and only the compiled object shows it.
- **Compile first.** `make ARCH=arm64` doesn't compile the units `config/nonmatching-arm64.csv` lists, and
  `tools/arm64link.py` only reads `build/arm64/cc`. In a worktree with old objects both units seemed to differ in code
  (3/7 functions in funcdiff) until `make compile ARCH=arm64`.
- `baim3doc.o`, `pipequat.o`, `rpdbgerr.o` and `rwdbgerr.o`'s pieces have 12 sections against 10 compiled: empty debug
  sections the piece always writes. **Unconfirmed** whether the original objects had them; it doesn't stop them linking.
  (**Corrected:** the two are `.debug_pubnames` and `.debug_pubtypes`, with contents, in the original's slices:
  `2026-11-04-2115-arm64-link-veneers.md`.)

- `tools/foldsymptoms.py` refused two files for their wording, not their family: it wants `**Symptom:**` and `**Try:**`
  exactly, and `arm64-chained-assignment-store-order.md` had `**Symptom.**`, `**Cause.**` and `**Fix.**`,
  `multiply-after-a-call-from-reassociate.md` `**Try (mechanism inferred, not traced):**`. Both files reworded.

**Next:** land the list removals (`nonmatching-arm64.csv` loses the two rows). Two more units match every function and
don't link, not looked into: `Bike.o` (69/69; 16 more bytes in `.rodata`, 6 bytes of `.text` differ) and `MobileMenu.o`
(282/282; `.bss` 0x200 short, so a variable's size or a missing one).
