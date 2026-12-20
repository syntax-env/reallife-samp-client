# A nested MIN keeps a clamp a branch

Family: 4.6

**Symptom:** a float clamp where ours is too long (or short) and the original threads the `MAX` through the `MIN`:
`x >= hi` jumps straight to a block that tests `x < hi` again (`vcmpe; it lt; vmovlt`), and `x < hi` goes through
`x > lo` to that same block or to the join. Every operand order of `MAX(MIN(x, hi), lo)` and `MIN(MAX())` misses, and
an identity inline around `x` matches, though there's nothing for one to be.

**Try:** nest the MIN, `MAX(MIN(MIN(x, hi), hi), lo)` (`CPostEffects::Render` and `MobileRender`, both architectures,
#956). The module-level SimplifyCFG's `FoldTwoEntryPHINode` only touches a phi with two predecessors: the plain MIN's
arms are empty after EarlyCSE, so it becomes a select and jump threading can't see it. The nested MIN's outer phi has
three, the test of the inner MIN's select and both ways out of the outer test's block, so it stays a branch, and the
block after it
has several predecessors, so EarlyCSE drops its available loads and the MIN below keeps its own load. Which is what to
ask when something opaque seems to be needed in a ternary's arm: how many predecessors does the merge have? Mind the
order: of the nestings tried only this one matches. Probing with a `static inline` is misleading too: if every call
passes one constant, IPSCCP folds it before the module SimplifyCFG (opaque bounds looked useless until the probe was a
plain `inline`).
