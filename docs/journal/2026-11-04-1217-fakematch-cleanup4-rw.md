# FAKEMATCH cleanup round 4: bameshop, baim3d, p2altmdl

Batch: #1068 (TriStripFollow, main target), #484 (RwIm3DSetTransformPipeline), #1062 (RXPACKETCLUSTERRESET). IR
method (docs/decompiling.md §5) on the shapes round 3 left. No FAKEMATCH closed; the three comments carry the new
findings.

## Done

- #1068: the arm64 shape (`nextEdge = NULL;` for the two inner returns, `return addedTris;` for !bestTri,
  `while (nextEdge)`) now matches **arm64 exactly** once two more locals declared after otherEdge take mem2reg's
  quick path. armv7 goes from 592 to 590 bytes (closer: entry and nextEdge's header register now match).
- #484 and #1062: more forms ruled out (below); FAKEMATCH comments updated.

## Learned

- #1068, arm64: the two differences round 3 left (w19/w20 swap, one mov order) are the loop header's phi order. The
  original's is stripLen, nextEdge, otherEdge, addedTris; ours was stripLen, otherEdge, addedTris, nextEdge
  (permuting the header phis in the optimised IR gives the original). The chain: SROA hands mem2reg the allocas
  last to first; each quick-path alloca's slot gets the list's last entry (retval, then the quick parameters, then
  nextEdge), so nextEdge is processed before otherEdge only if two quick-path locals are declared after otherEdge
  (`tools/m2rorder.py`); mem2reg's phis are the reverse of that order, JumpThreading drops retval's phi, LoopRotate
  reverses the rest and GVN puts the stripLen phi first. A probe with two dummy single-store locals and a form where
  nextIsLast and otherIsLast each have a single store (a ternary, no `= FALSE`) both match arm64 byte for byte.
  nextIsLast and otherIsLast are `DW_AT_const_value 0` in the DWARF, which a single `= FALSE` store and no other
  store would also give: the next lead is a source where those two are only ever set to FALSE (and the computed
  "is last" values live elsewhere or only in the conditions). Unconfirmed: no such source found yet.
- #1068, armv7 with that order: 590 bytes; only the not-last path's copy block is left (`mov r1, r0` there, then
  `b` to the latch, where the original branches straight to the latch and copies at the latch). Header and latch phi
  permutations, single-branch weight sweeps (164 variants) and moving the latch-side blocks to every position (224
  variants) don't give 596. The armv7 original also tail-duplicates the merged not-last test (two `cmn` copies,
  both to the latch), so the not-last test is merged in the IR as in the arm64 shape, unlike the FAKEMATCH's IR.
- #484: `X = pipeline ? pipeline : P;` and `X = pipeline ?: P;` into the global, `(void)&X, X = pipeline;`, are 76
  bytes; `X = pipeline;` followed by a test (`if (pipeline == NULL)` or `if ((X = pipeline) == NULL) X = P;`) is 88.
  A memcpy of the parameter in the `pipeline` arm computes the address first and gives the original's select and
  single store (64 bytes), but the return's GOT loads stay after the store, and arm64 doesn't match. The line rows
  fit `if (pipeline)`, `{`, store, `}`, `else`, `{`, store (the P load 6 lines after the `if`).
- #1062: `memset((_cl), 0, sizeof(RwUInt32))` gives the same armv7 object as the cast (every function) and the same
  arm64 code; the unit's headers don't declare memset. The two one-word spellings can't be told apart from either
  binary; separate field stores still fail both builds.
- Harness: `lib/armeabi-v7a/libGTASA.so` (shared by every worktree through the `lib` symlink) was overwritten during
  this session (about 12:07 and 12:12 UTC) by a relinked build of 62577492 bytes (the original is 62578488): its code is
  the same but `.symtab`/`.strtab` differ, so `make` reports non-identical everywhere. This tree's
  `build/libGTASA.so` is identical to the copy extracted from `gtasa-v2.10.apk`. Re-extract the original before
  trusting `make`.

## Next

- #1068: find the source for the two quick-path locals (nextIsLast/otherIsLast with one `= FALSE` store each is the
  candidate the DWARF allows), then the armv7 copy block on top of the arm64-exact shape.
- #484: still a C++ form whose -O0 IR computes the store address before the stored value in both arms.
