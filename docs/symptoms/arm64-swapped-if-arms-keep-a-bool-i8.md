# `if` arms swapped keep a bool `i8` and duplicate its test

Family: 4.8

**Symptom:** On arm64 a block under a late `if` belongs after the function's `ret`, with its own copy of the following
`if (b)` test (`cbnz wN, then; b end`), and ours keeps it inline. The block placement trace shows
`non-cold CFG conflict`
at 50/50 on the join, and a 5:1 `!prof` fixes arm64 but breaks armv7, so no weight is the cause. On armv7 the same
function has byte arithmetic on the bool (`orn; and #1`, sunk into a late block) where plain assignments give
`lsls; moveq`. The location list of the bool has constants only, `=0 =1`.

**Try:** Swap an earlier `if`'s arms and invert its test, so that the arm setting the bool to a constant comes second:
`if (a == 0 || b < 100) { ...; } else { bRestore = true; }`, not
`if (a != 0 && b >= 100) bRestore = true; else { ... }`.
`!(a != 0 && b >= 100)` as the test doesn't do it (**unconfirmed** why: the `||`'s branches look like the reason).
InstCombine's walk pushes a block's successors and takes the last one, so here it reaches the final join through the constant arm, before
the other arm's phis. `SliceUpIllegalIntegerPHI` follows users only, so it slices just the join's phi to i1
(`-debug-only=instcombine`: `SLICING UP PHI`), and the trunc it adds is canonicalised to an `icmp` that keeps the
earlier phis i8. The join now branches on an i1 phi, so `FoldCondBranchOnPHI` and JumpThreading's
`DuplicateCondBranchOnPHIIntoPred` apply (`-debug-only=jump-threading`: `Duplicating block`). The copy sits before the
hit block, so the hit block keeps the other test and isn't next to the copy, and branch folding can't tail-merge them.
On armv7 the result is the same bytes as a single test. An IR edit shows the shape: give the block its own test and move
it after the join.

Check the line table for room: lines with no code between the two sides of a test are the swapped arm.
`CStuntJumpManager::Update` (#1834): the seven lines between the first arm's end and `if (bRestore)` have room for the
`else`, and the first assignment's `=1` starts at the same address as the original's. This also removed the `SetRestore`
FAKEMATCH of #1162.
