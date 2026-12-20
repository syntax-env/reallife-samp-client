# 2026-11-30: RxLockedPipeUnlock's stand-in made row-exact and kept (#1298)

**Done:** `RxLockedPipeUnlock`'s FAKEMATCH stand-in, `if (pipeline != NULL) { for (n = 0; n < pipeline->numNodes; n++) {} }`,
is now `{ RwUInt32 n; for (n = 0; n < 2; n++) { } }`. It reads nothing, so it no longer takes the real NULL test's row
or merges the `numNodes` load's row to line 0. The tag goes. Both builds are identical, `cuenums` is 0/0/0, `dwcmp` is
OK on both targets, and the function's opening rows follow the original's pattern (1704:29, 1705:29, 1704:9, 1707:23,
1707:13 against our 863:26, 863:39, 863:9, 865:23, 865:13).

**Decided (maintainer):** what the original had in its 65 code-less lines (1639-1703) can't be read from the binary. A
code-less local there is needed for the outputs-compaction loop's r4/r6, and this is the one form that also gives the
original's rows. The comment marks it a stand-in, unconfirmed.
