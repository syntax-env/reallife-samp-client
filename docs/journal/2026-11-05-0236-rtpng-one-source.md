# 2026-11-05: rtpng, one source for both architectures

**Done** (#1994; `make` and `make ARCH=arm64` identical)
- `rtpng.cpp`'s `RTPNGFAIL` and `RTPNGFAILCLOSE` are gone, with their `#if`. The failure paths are plain early returns,
  flat as the columns say (everything after each test sits at the test's own indentation, so there was no `else`).
- `RtPNGImageWrite`: `png_ptr == NULL`, `info_ptr == NULL`, `rowPointers == NULL`; a separate `info_ptr = ...;` before its
  test. `RtPNGImageRead`: `== NULL` on the first two, `!` on `RwImageAllocatePixels` and `rowPointers` (`738:22`/`738:21`,
  `755:22`/`755:21`: the load one column right of the branch), and `else image = NULL;` on `if (image)`.
- `rtanim`'s `interpFrame` and `hdr`: nothing to do. Both are in the DWARF on both builds (`tools/locals.py`, 921 and 971 in
  `RtAnimInterpolatorSetCurrentAnim`), and `tools/dwcmp.py` reports no missing or extra local in the unit.

**Learned**
- Why the two architectures looked different: armv7's scheduler puts a phi's constant before the block's calls and arm64's
  after them, so the same IR merges differently, and the constant has to be in each failure block for armv7. It only is
  when SimplifyCFG threads each failure path past the `cleanup` block, which depends on the phi's order, which depends on
  `!x` against `x == NULL`. Symptom: `not-x-against-null-compare-sets-cleanup-threading.md`.
- `-Xclang -disable-lifetime-markers` is a quick test for "is it the `cleanup` block?": it matched `RtPNGImageWrite` on both
  builds at once. It isn't the answer (`RtPNGImageRead`'s frame needs the markers), but it pointed at the right block.
- AArch64RedundantCopyElimination hides a literal null after `cbz`. Symptom: `arm64-drops-a-null-copy-after-cbz.md`.

**Unconfirmed**
- `else image = NULL;` in `RtPNGImageRead`: the null on that edge and the single `RwStreamClose` are confirmed (armv7's branch
  target, arm64's `836:13` row; an `else` with its own close and return gives `0:29` there). The spelling isn't: line 835 is
  the only line free for it, which fits this one-liner, and no other spelling that gives the phi was found. It isn't marked
  FAKEMATCH because the assignment is what the code shows.
- The `if (stream) ... else image = NULL;` in `RtPNGImageWrite` was already there; `return NULL` would give the same IR
  shape, not tried.

**Left**
- `rtanim`: `tools/dwcmp.py --loclists` differs on `triggered` (`RtAnimInterpolatorAddAnimTime`, `SubAnimTime`) and `outOffset`
  (`AddSubInterpolator`): an `= 0` at the declaration, by the look of it. Code matches; not looked into.
- Columns in `rtpng.cpp` that differ without changing code (the `switch` cases' indentation, wrapped calls) weren't chased.
