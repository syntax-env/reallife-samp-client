# 2026-10-30: InteriorKitchen from source (#141)

## Done

- Promoted `InteriorKitchen.cpp` to `src/Code/Interiors/`: 2/2 functions match, and the linked library is
  byte-identical. `Interior_c::Kitchen_FurnishEdges` (2028 bytes) was 44 bytes short with a smaller frame.
- No FAKEMATCH: each change follows the original's line table and columns.

## Learned

- The 8-byte frame difference and the extra spills (`numUnitInfos`, `top`, the raw `m_depth`) came from one loop:
  the original's third edge loop compares `currY - 1 < m_depth - 2`, which keeps the raw depth live from the start
  of the function. The source decrements `top` before that loop (`top--;` at line 282, the row's column is the
  `--`) and loops `currY <= top`. InstCombine folds `(x + 1) < (y - 1)` only when the bound has one use
  (`docs/symptoms/loop-bound-folded-from-a-decremented-local.md`).
- The door/window clamp's long select chain is an else-if case table (both sides, right only, left only, neither)
  testing `leftMin > 0 && rightMin > 0`; the `&&`'s column (18 with tab indentation) gave the first operand's
  length (`docs/symptoms/select-chain-from-an-else-if-case-table.md`). The branch bodies are a guess: assigning
  only the zeroed side also matches.
- Columns were consistent with the original's other lines too: `leftTile = MAX(...)` on its own line after the
  declaration (column of `MAX`), and `if (PlaceFurniture(...))` for the corner units (column of the call).

## Next

- Chunk #141 has no units left.
