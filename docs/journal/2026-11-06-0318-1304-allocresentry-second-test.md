# #1304: RwResourcesAllocateResEntry without its extra scope

## Done

- `RwResourcesAllocateResEntry` (baresour.cpp) no longer needs the FAKEMATCH scope and `cleanupScope`. The allocation is
  now split in two: `if (fits) { entry = RwMalloc(...); if (!entry) {...} } else { entry = NULL; }`, then
  `if (entry) { ...; return entry; }`. The first free-list branch also assigns `entry` before freeing it.
- With that, bytes, DWARF (locals, blocks and location list ranges from `llvm-dwarfdump -c`) and line rows agree on
  armv7 and arm64, apart from columns that are whitespace (below).
- Corrected the row in `docs/decompiling.md` §4 that named this as a FAKEMATCH; new symptom file on no-row base
  computations.

## Learned

- Two hints no earlier pass used, both from ranges rather than shapes:
  - `entry`'s location list covers the first free-list branch, where the draft had no `entry`. `dwcmp --loclists` shows
    the same `r6 [2]` for both: only the ranges differ.
  - The base computation at `+0x6c` and `+0x12a..+0x13a` has no row in the original (`0:N`) and a macro line in ours.
- Those instructions have no location because SimplifyCFG's first run hoists them out of both arms of `if (entry)`
  (`-print-after-all`: the location-less loads and `gep` appear there). JumpThreading then copies them back into each
  arm and removes the test, which is why no row or instruction of it is left.
- The test's block is the multi-predecessor join the earlier passes on the issue predicted between the arena test and
  the free-list code: it stops both EarlyCSE runs.
- `entry = NULL` before the `if` matches the bytes and rows but cuts `entry`'s location list; the `else` gives the
  original's.
- The wrapped lines the columns imply were checked in a scratch copy: `cur =` / `end =` with the macro on the next line,
  and `RWRESOURCESGLOBAL(res.maxSize)` on line 369, give the original's columns and explain the 420 to 423 gap.
  clang-format joins them, so they stay on one line in `src/`.

## Decided

- Nothing new.

## Next

- **Unconfirmed:** the spelling of the folded test (`if (entry)` against `if (entry != NULL)`, say) and what fills the
  rest of the gap at lines 377-395: nothing of them reaches the binary.
- Column differences left: 371 is `(RwResEntry *) RwMalloc` (a space clang-format removes), 219 is
  `RwResourcesFreeResEntry`'s spelling of `*entry->ownerRef = NULL`, which wasn't looked at.
