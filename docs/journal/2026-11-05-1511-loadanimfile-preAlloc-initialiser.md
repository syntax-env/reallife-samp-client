# 2026-11-05: LoadAnimFile: pPreAlloc's initialiser; the #1085 FAKEMATCH stays

**Done**

- `uint8 *pPreAlloc = NULL;` at its declaration, no `else` arm. Bytes unchanged on both builds. pAnim's location list and
  frame slot now match, and so do all of `pPreAlloc`'s ranges (`docs/symptoms/null-initialiser-keeps-location-lists-alive-through-a-join.md`).
- The FAKEMATCH in case 4 stays, its comment updated. Issue #1085 isn't solved.

**Learned**

- Ruled out on armv7: `bFirstNode = false;` after the switch instead of in the `if (bFirstNode)` block (gives `cbnz`);
  the pPreAlloc fix alone (gives `cbnz`).
- The DBG_VALUE theory in the issue holds, but it isn't specific to case 4. IR edits on the optimised output: a constant
  `dbg.value` of `bFirstNode` (or of `iNumKeys`) at the end of all eight case blocks gives the original's bytes;
  `undef` doesn't. With `bFirstNode` and the if-block load's location and dbg.value dropped, all first-path locals match.
  So the statement may be common to the four cases, on the code-less line before each `if` (1188, 1197, 1206, 1215).
  How that fits the source: **unconfirmed**. Why peeled cases 2 and 3 still fold: not traced.
- A new witness: 16 rows differ between the line tables, all line 0 in the original, and none in ours. In all eight case
  copies, the `m_pKeyFrames` load and the `iNumKeys` load inside the `if` have no location, and that `iNumKeys` load has
  no `dbg.value` either. The first SimplifyCFG hoist (`getMergedLocation` gives null for different locations), GVN's new
  address instructions and LICM's hoist are the places that drop a location; none fits yet. `MachineSink` doesn't drop
  it, and moving the load before the branch in IR gives the same bytes.
- `tools/dwcmp.py --loclists` compares shapes, not ranges: pPreAlloc's differences didn't show. Diffing each local's
  ranges from `llvm-dwarfdump -c` found them, and the 16 rows came from a line-0 diff of `tools/lines.py --obj`.
- The line-0 row at a reload in mid-block is there because a location range starts at it (`PrevLabel` in
  `DwarfDebug::beginInstruction`), so it's not a tail merge.

**Next**

- Find what leaves those two loads with no location: that statement is likely the FAKEMATCH's too.
- `loc! node:1358` (a `r6` range at +0x808..+0x818) and `loc! key:1533` (ours has no location) are still open in the
  same function, in the ANPK path after the first `return`; not examined.
