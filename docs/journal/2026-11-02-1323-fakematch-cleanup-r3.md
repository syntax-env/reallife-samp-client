# 2026-11-02: FAKEMATCH cleanup, round 2 batch R3 (audio and font)

**Done**

- #440 closed: `CAEStreamTransformer::Initialise` copies its key with a plain one-line loop, `key[i] = temp[15 - i]`,
  with `temp` written last byte first, instead of the copy unrolled by 4. The DWARF agrees now (its `i` is 0, then 1;
  the unrolled copy gave 0, then 4) and the store sits at the `=`'s column (20:10). The array's real byte order can't
  be recovered: any copy whose load and store strides differ, or the file built with `-fno-builtin`, gives the same
  code and DWARF. The source comment says so.
- #465, #669: not solved. The FAKEMATCH comments now say what the line table shows. In `GxtCharMakeUpperCase` the
  store is `*dest = (GxtChar)(*src - 32);`, which its column fits (same code).
- #442, #530, #533, #731: not solved; a `Released.` comment on each lists what's new.
- `make` identical; `make fakematches` 118 to 117.

**Learned**

- A copy loop over a constant local array becomes a `memcpy` (loop idiom) whenever load and store share a stride. The
  original's single vector constant is the loop vectorizer's work on a copy that isn't a `memcpy`
  (`docs/symptoms/copy-loop-vectorized-not-a-memcpy.md`).
- `GxtCharMakeUpperCase`: the original's columns put the whole range test on an `&&` (col 21 of
  `\t\tif ((*src >= 'a') && (*src <= 'z'))`). That `&&` lets EarlyCSE share the `zext` with the then-block, and
  SimplifyCFG then speculates the one-`add` block into a select. A bitwise `&` matches the bytes but not the `cmp`'s
  column (`docs/symptoms/and-range-test-speculated-into-a-select.md`).
- Line-0 rows carry the previous row's column (LLVM 5's DwarfDebug), so a `0:66` says nothing about column 66
  (`docs/symptoms/line-zero-rows-keep-the-previous-column.md`).
- `CFont::GetCharacterSize`'s Japanese branch, all at 696:60: LLVM 5's `getMergedLocation` keeps only identical
  locations, so merged copies can't make one column. It's a macro, and no single expression gives the call, scale,
  edge order its code needs.
- Pedless `Initialise` (#530): IR surgery on all 120 orders of its five memory operations finds none that matches.
  The best leaves only the bool memset's word and byte stores swapped. So the original's IR differs in content, not
  only in order.

**Next**

- #465: find what keeps the `&&` form's then-block at two instructions (the `zext` not shared).
- #731: trace the scheduler (`-debug-only=pre-RA-sched`) on the natural form to see which tie puts the slot first.
