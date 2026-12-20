# A branch to `movs r5, #0` on armv7 and straight to the join on arm64

Family: 4.2

**Symptom:** after a null test, armv7's false edge goes to a `movs rN, #0` just before a shared block, although `rN` is
already zero there. Ours branches to the shared block itself, and every instruction aligns (`tools/idiff.py -b`
reports one branch target). Arm64 has no such `mov`, as if nothing were assigned: AArch64RedundantCopyElimination
removes a copy of zero after a `cbz` on that register, then the edge's empty block folds away.

**Try:** the join has a phi with a literal null on that edge, so the source assigns it: `if (image) { ... } else image =
NULL;` in `RtPNGImageRead` (#1994). An `else` with its own call and `return NULL` gives the same bytes, but read the row
of the shared block: on arm64 it stays `836:13` with one call in the source, and turns into `0:N` when two different
lines are tail-merged. Armv7's block is `0:N` either way (it also merges failure paths), so only arm64 tells them apart.
