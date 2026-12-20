# 2026-11-01: pathfind.cpp builds from src/ (chunk #90)

**Done:** `Code/Control/pathfind.cpp` moved from `wip/` to `src/` (93/94 by funcdiff; `make` identical).

- `FindNextNodeWandering` matches (968 -> 972), with a FAKEMATCH (#1075): `if (pCurrentNode && !pCurrentNode->IsEmpty())`
  around the region and distance checks, the "near enough" path `StartNode = *pCurrentNode; goto StartNodeFound;`,
  and the `FindNodeClosestToCoors` call unconditional before the label. `OriginalNode = *pCurrentNode;` alone in the
  null check's block (2391's load has the column of `OriginalNode =`), and the distance test reads
  `FindNodePointer(*pCurrentNode)` (the 30 characters before `->Width`).
- `DoPathSearch` (same size, spill choice) went in `config/nonmatching.csv` with the previous session's analysis.
- `SwapEndianness<CPathNode>` is a `T` symbol in the original: an explicit specialisation (`template <> void
  SwapEndianness(CPathNode *) {}`, as in the other units), not an explicit instantiation (which gave a weak copy in a
  COMDAT section and an extra `.ARM.exidx` entry, so `make` wasn't identical).

**Learned (why the goto):** traced with `-debug-only=jump-threading,sroa`. StartNode is split by SROA into two i16
halves as soon as anything touches `Region` alone (non-whole-alloca loads and stores are made unsplittable in
`splitAlloca`). In the original the near path still runs the merge's `IsEmpty()` test, so the merge's phi is
`[trunc(call), trunc(load)]`, which InstCombine folds into one trunc of an i32 phi (the `uxth` at line 0 after the
call): one register, no spill. For that, the first jump threading must not thread the near path past the test:

- with a `if (StartNode.IsEmpty()) StartNode = Find...;` in front (ours before), the near path is threaded past it
  (LVI knows the value from the 2394 test), and then past the merge's test through that edge;
- with the near value LVI can't relate (a fresh load, another variable), that pre-call test stays on the near path
  and the merge's test is threaded through its false edge instead (s1/f5: 1004/968 bytes);
- two calls (far block and else) aren't merged: CVP marks only the far call's `this` nonnull (1016 bytes);
- testing `OriginalNode` at 2394 instead costs 20-30 bytes (its later `IsEmpty()` at 2516 changes).

So the near path has to skip the call with no test (a goto) and carry a value LVI doesn't know: `StartNode =
*pCurrentNode` and `StartNode = OriginalNode` both match. What's not explained: the line table has the call at depth 2
(2407:15), one tab deeper than the draft's. Symptom file `near-path-threaded-past-a-shared-retest.md`.

**Next:** #1075 (a natural form for FindNextNodeWandering's near/far test), DoPathSearch's spill choice (in
`config/nonmatching.csv`). The dwcmp leftovers in FindNextNodeWandering (GetCoors inlined once at 2447 and twice at
2451 in the original: the loop's DiffX/DiffY lines; `operator==` at 2516) don't change the bytes.
