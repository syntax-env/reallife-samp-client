# 2026-11-03: FindNextNodeWandering's nearest-node test without the goto (#1075)

**Done**

- `CPathFind::FindNextNodeWandering`:
  - The `pCurrentNode` block now holds only the region-loaded early return.
  - One test picks the start node:
    `if (!pCurrentNode || pCurrentNode->IsEmpty() || <far test>) StartNode = FindNodeClosestToCoors(...); else
    StartNode = *pCurrentNode;`
  - The `goto StartNodeFound` and its `// FAKEMATCH` comment are gone.
- Checks: pathfind.o is 94/94 functions (26226 bytes), `make` is identical, and the format check passes.

**Learned**

- The original's rows give the layout:
  - 2389:6 and 2394:6 are depth-1 `if (p...`. 2391:16 is `OriginalNode =` at depth 2. 2396:7 is `if (!IsRegionLoaded`
    at depth 2.
  - 2405 is one line at depth 1, with rows at 7, 153, 185 and 190. The call is 2407:15, `\t\tStartNode =
    FindNodeClosestToCoors(` at depth 2. The `IsEmpty` test is 2414:6.
  - So the call is the body of a long depth-1 condition, not a statement after the `pCurrentNode` block.
- The re-tests of `pCurrentNode` in that condition cost nothing: jump threading resolves them from the 2394 test. The
  near path still reaches the 2414 test with no test of `StartNode` before it, which is what the goto was for.
- Four spellings are byte-identical:
  - `!pCurrentNode` or `pCurrentNode == NULL` first
  - `*pCurrentNode` or `OriginalNode` in the `else`
  - the inverted `if (pCurrentNode && !IsEmpty && !far) StartNode = *pCurrentNode; else call`
- Tab-indented one-line probes put `FindNodePointer` and `Width` 32 columns apart, as in the original (153, 185). The
  rest is spacing:
  - The original has one more character before the condition (7 against our 6).
  - Its `Width/8.0f` has no spaces (190 is 5 past `Width`, ours 6).
- Parallel `tools/cc.sh` runs under wine can fail silently (no object, no error): compile variants one at a time.
