# FAKEMATCH cleanup round 3: RenderWare and OS wrapper

Batch: #484 (baim3d), #798 (native), #1062 (p2altmdl), #1068 (bameshop), #1081 (xboxtex), #1298 (p2define),
#1304 (baresour), #1266 (LIBStringUtils). Arm64 oracle first, then the IR method (docs/decompiling.md §5).

## Done

- #798 closed as undecidable from both binaries: an empty loop body fails on both (armv7 1372/1384, arm64
  1884/1904); the reconstruction, one `*p = *p` per stream and per-element or per-byte copies all match both, and
  the body's scopes leave no code, so the DWARF drops them either way. FAKEMATCH tag replaced by an evidence comment.
- The other seven stay FAKEMATCH; the comments of #484, #1062 and #1068 now carry the arm64 findings.

## Learned

- #484: the original's hoisted `RwEngineInstance + offset` has no line row (the E GOT load falls into the function's
  opening row): a SimplifyCFG hoist from two copies with different lines. The FAKEMATCH's local gives those
  instructions its line instead. Frontend-IR edits of the natural if/else that give the original exactly (64 bytes,
  location-less hoist): the `pipeline` arm's parameter load moved after its address computation, or replaced by
  the compare's load. Clang evaluates a scalar `=`'s right-hand side first, so no plain assignment gives that.
  arm64 also needs the single address (natural forms: 56 bytes, the add after the branch).
- #1062: arm64 rules out `memset((_cl), 0, 8)` (an 8-byte clear, 292 bytes) though it matches armv7; separate
  stores give two `strh` at different bases on arm64 (the same LSR base choice armv7 shows); `memset((_cl), 0, 4)`
  matches both.
- #1068: arm64's original shares the v3 append between all four paths and loops on `cbnz nextEdge`, nextEdge null
  on the leaving paths (`docs/symptoms/arm64-shared-tail-shows-loop-exit-through-null.md`). The source with those
  returns as `nextEdge = NULL;`, `return addedTris;` for !bestTri and `while (nextEdge)` is 804 bytes on arm64 (a
  w19/w20 swap and one mov order left) but 592 on armv7; declaration and init orders don't move either.
- #1081: arm64 needs the conditional block too (a plain block: 1228 bytes against 1144); `if (doColorCompare)` and
  `if (colorTable[0] <= colorTable[1])` both match both builds.
- #1298: arm64's difference (1764 against 1756) is in the inlined CalcUnlockPersistentMemSize arithmetic and
  doesn't depend on the `= 0` initialiser, so arm64 can't judge it until that's fixed.
- #1304: arm64 shows the same mechanism as armv7 (the free-list code's `add x8, x8, w9, sxtw` recomputes the base);
  without the scope it's 496 bytes against 500.
- #1266: the column-consistent lead byte differs on arm64 in the 3-byte block (narrowed to i16: `bfxil #12, #4`
  instead of `lsr #12; orr #0xe0`) while its 2-byte block matches; on armv7 the 2-byte block differs. Casts on the
  column form (`(char)`, `(unsigned char)`, `(int)`, `0x1F << 6` parenthesised) don't help on either.
- Harness note: arm64 `funcdiff.py` crashes (`KeyError: '.rel.plt'`) when a scratch copy has another file name
  (its static initializer); compile scratch copies under the unit's own basename in separate directories.

## Next

- #1068: the arm64 shape plus whatever gives armv7 the not-last copy block's second predecessor (IR method on the
  x1 shape described in the FAKEMATCH comment).
- #484: a C++ form whose -O0 IR computes the store address before the stored value in both arms.
