# 2026-11-30: GetNearestCarPassengerDoor's rear-right door kept as final (#1285)

**Decided (maintainer):** `CCarEnterExit::GetNearestCarPassengerDoor`'s tandem rear-right door keeps its nested `if`s,
with the `else` branches re-storing the 999.0 default and the inverted innermost test. The FAKEMATCH tag goes. The
comment keeps the mechanism and the line-table disagreement: the door's rows have the other doors' `&&`-chain columns,
including a fourth no-code operand at column 88.

**Learned:** no form found matches both the bytes and the columns.
- The plain `&&` chain is 1092 bytes against 1008.
- Many fourth operands were tried: comparisons, `const` loads, non-foldable inline calls, operands reusing
  `bFreeDoor`.
- Also tried: an `else` on the first door, a ternary chain, and the PC's re-tested `bRequireSeatNotBeingUsed`
  (1064 / 1372).
- A fail-first else-if ladder also matches both builds, with `dwcmp` OK, and needs no inverted test. It has the same
  evidence status, and wasn't taken.
