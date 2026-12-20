# An `||` chain's last tests come out in the wrong order: a cast shared by two terms stops the fold

Family: 4.2

**Symptom:** in `if (A || B || C || D)`, where B's block loads something (so A stays a branch of its own), the
tests after A come out in another order than the original's, and no order of the terms seems to fix it. The line
table fits `||`: the merged branch has the `||` after the second term as its column, then a `0:<same column>` row. In
`CompareRequest` (#1381) ours tested a < sorted, a > end, b < sorted, b > end, where the original has a < sorted,
b > end, b < sorted, a > end. This supersedes §4.2's two `CompareRequest` rows (the `t1 || (t2 | (t3 | t4))`
FAKEMATCH, and "three `||` terms after a load come out in the wrong order").

**Try:** the term orders again with no casts in the folded terms, so the shared values are computed once before them.
Reassociate doesn't reassociate `i1` expressions (it returns before linearizing them), but it does canonicalize every
commutative operator's operands first, the lower-ranked operand on the left (`canonicalizeOperands`, ties left
alone), and the code generator emits the `or` tree's leaves left to right. SimplifyCFG's FoldBranchToCommonDest folds
the chain into the block after A as `or(or(t2, t3), t4)` only if each folded block holds nothing but its compare (or
one bonus instruction with one use). A compare's rank is 1 + its highest operand's (only loads and calls get
positions), so two compares against the same end pointer tie and one against the entry block's `sorted` ranks lowest.
`CompareRequest` matched as `a < sorted || a > sorted + numberOfEntries || b < sorted || b > sorted +
numberOfEntries`, comparing the `const void *` parameters themselves: `or(or(a > end, b < sorted), b > end)` becomes
`or(b > end, or(b < sorted, a > end))`, the original's order, on armv7 and arm64. With `(CStreamingInfo **)` casts on
b, the cast is one bitcast with two uses (both b tests), which stops the fold, so earlier sweeps of all 24 orders
(with the casts) never saw this one fold.
