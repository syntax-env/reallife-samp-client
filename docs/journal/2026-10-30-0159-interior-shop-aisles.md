# 2026-10-30: InteriorShop from source, chunk #142 done

## Done

- `Code/Interiors/InteriorShop.cpp` matches (10 of 10 functions) and moved from `wip/` to `src/`; `make` stays
  identical. `Interior_c::Shop_FurnishAisles` (576 bytes against 600) was its last function and #142's last unit.
- No FAKEMATCH: the new shape follows the original's line table and columns. One part is a guess and says so in the
  source: the body of a loop the optimiser deletes (below).

## Learned

- Decoding the columns (tab indentation, a tab is one column) rebuilt most of the function's text. The original is
  written tight (`for (i=0; i<width; i++)`: the latch's `++` at column 22; `left+i` at 16; `bottom+j` at 37), and:
  - line 490's `top` argument is computed at column 23, an operator after `top`: `top+1`, so `top = m_depth - 4`
    and `right = m_width - 4`; lines 479/480 then read `width = right-left+1`, `height = top-bottom+1` (columns 21/26
    and 27 are the `-` and the `+`);
  - the early return is `if (right<left || top<bottom)` (the first operand's compare takes the `||`'s column, 17);
  - the dispatch at line 499 is not a `switch` (its keyword would be column 3) but an else-if chain on
    `i%aisleSize==N` (condition at column 7, `%` at 8) that SimplifyCFG turns into the same `tbb` switch;
  - line 501 is `if (i==width-1)` alone (the compare at its `==`, column 9, the branch at the condition's start, 8),
    with case 0's loop at line 511 in an `else` (four tabs) and lines 502-508 with no code.
- That shape alone was still 576 bytes. What restores the original's `orrs` with the hoisted `m_depth < 8` flag is
  something in the `i == width - 1` branch that's still there at the first SimplifyCFG after loop rotation but gone
  before the late one: an empty `for` loop (LoopDeletion removes it, and its scope and variable vanish from the DWARF,
  which fits lines 502-508). Then case 0's test merges with its loop's guard only after GVN has made the three loops'
  guards one compare, so InstCombine can't invert it into the early return's compare and GVN can't fold it. An empty
  branch, a `continue`, or a dead `currY++` don't do it; a loop with any dead body does (any bound). New symptom:
  `docs/symptoms/flag-ored-into-a-test-needs-a-deleted-loop.md`.
- Method that found it: rebuild the function in tab-indented, line-numbered form (padding to the original's line
  numbers), compare our `llvm-dwarfdump --debug-line` rows with the original's row by row, then read
  `-mllvm -print-after-all` to see at which pass the merge happens and what has to delay it.

## Next

- Chunk #142 has no units left.
