# 2026-11-04: arm64 RenderWare units (#1739, #1758, #1740, #1756) and the pieces' section counts

## Done

- `EmuBufferReading`, `opengllights`, `openglpipe` (#1739, #1758) and `EmuImmRendering` (#1740) link from source on
  arm64. `bameshop` (#1756) is 27/28: `TriStripFollow` is left, the armv7/arm64 conflict in its FAKEMATCH note (#1068).
- `tools/split64.py`: four fixes to the arm64 pieces (below). Together with the source fixes, `tools/arm64link.py` goes
  from 291 to 328 of 711 units. `JFDCTFLT` and `restart` went back into `config/nonmatching-arm64.csv`.

## Learned

- `_constant_pools`' `inside` set took in `.rodata`'s STT_SECTION symbol, so the first entry of `.rodata` (`palquant`'s
  1/255) was never a pool and every unit using that constant kept its own copy, one `.rodata` difference each.
- `_model_counts`' estimate of an object's sections equals what a matching unit compiles to; what was wrong was the
  pieces, which often had more. `plan_counts` then took the excess back from the nearest object, whichever it was, and
  a unit compiled with more sections than its piece renames every later veneer (`.text`, `.symtab`, `.strtab` differ,
  far from the unit, with all its functions matching: that was `openglpipe`). An odd one to read: the diff is in
  `bl`s to `e843419@` veneers and in their names, off by one.
- A piece's extra sections came from a mapping symbol into an earlier object's merged entry (an empty `.rodata` to hold
  it, where the original had its pool section) and from `.rodata` cut too finely: neighbouring plain chunks, a pool cut
  by entries no code loads whole, and pools at an object's end that are really the next user's, whose mapping symbols
  were merged away.
- Strings can't be handed to another object that way: the relink changes (ld tail-merges across string sections).

## Decided

- A piece may never have more sections than the estimate: `fit_pools`. Pools other objects use are reverted to plain
  last, since a later unit built from source merges into them.

## Next

- `TriStripFollow` (#1068) is what's left of `bameshop`.
- `JFDCTFLT` and `restart` differ in `.rodata`. `JFDCTFLT` comes out 0x10 bytes longer: its constants sit in the run
  at `JDTRANS`'s end, shared with `JIDCTFLT`, which `fit_pools` doesn't hand over cleanly. **Unconfirmed** that this is
  all of it, and `restart`'s cause wasn't looked at (check with a link of the unit alone, comparing `.rodata`).
- `_rwOpenGLLightsOpen` shows statement order is worth permuting first on arm64: see
  `docs/symptoms/arm64-cset-order-shows-statement-order.md`.

**Merge note:** the `split64.py` changes described here were replaced by #1943's (#1942 was closed), and the
source fixes here went in together with #1761's and #1854's on top of those tools. With everything in, 407 of 711
units link. `opengllights.o` and `openglpipe.o` are still in `config/nonmatching-arm64.csv`, as they relied on #1942.
