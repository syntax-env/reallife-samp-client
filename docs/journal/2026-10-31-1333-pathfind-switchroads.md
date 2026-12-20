# pathfind.cpp: the SwitchRoadsOffInArea pair matches (#90)

## Done

- **`wip/Code/Control/pathfind.cpp`, 82 → 84 of 93.** `SwitchRoadsOffInAreaForOneRegion` matches once it follows
  the DWARF and the line table: function-scope `StartNode, EndNode, Node`; the coordinate test is one multi-line `&&`
  condition calling `pNode->GetCoors()` per component (lines 5216/5218/5220; the continuation lines' `&&` columns
  give their indentation); `ThisNodeHasToBeSwitchedOff`, then a `bool bNeedsChanged = false` flag (location list
  const 0) set in an `if (bBackToOriginal)`/`else` and tested; `pNodeToBeSwitchedOff` walks each of the two next-node
  chains (its location list moves from `pNextNodeToBeSwitchedOff1`'s slot to `...2`'s).
- `SwitchRoadsOffInArea` matches with the original's bug: the shift-down copy indexes `NodeSwitches[OldSwitch]`, not
  the inner counter (`docs/symptoms/copy-loop-that-never-advances-is-an-original-bug.md`); locals renamed to the
  DWARF's `OldSwitch`/`ClearSwitch`.
- No code change, DWARF fidelity: `These2NodesAreAdjacent` gets the DWARF's `pNode` and `Neighbour`, `AddNodeToList`
  its `Int16 HashEntry`, `FindRegionForCoors` and the X/Y helpers `ResultX`/`ResultY`, and DoPathSearch's
  `StartNode.IsEmpty()` test moves out of the block (line 1768 is at depth 1).

## Learned

- **RecordNodesClosestToCoors**: five `while`/`if(`/`else` spellings of the second loop give byte-identical code to
  the `for`; what's left is register allocation (the original spills SearchCoors' z, x, y to separate slots and walks
  ClosestNodes with a post-incremented pointer).
- **DoPathSearch**: the original keeps `pDistance` in a callee-saved register so its three early exits share one
  `*pDistance = 100000.0f` tail; ours reloads the stack argument in each exit and duplicates the tail.
- **GeneratePedCreationCoors** keeps compares InstCombine would have simplified (`eor #1; cmp #1` for the on-screen
  flag, `and #2; cmp #1; bhi` for the rand test): its close-range condition is probably built after the last
  InstCombine (a `?:` or a flag variable), not the plain `||` of `&&`s the draft has. Unconfirmed.

## Next

- GeneratePedCreationCoors' condition shape (above); AddInteriorLink's column-2 loop; the register-allocation
  near-misses (DoPathSearch, FindNodeClosestToCoors, FindNextNodeWandering, RecordNodesClosestToCoors).
