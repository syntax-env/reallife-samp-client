# A float `==`/`!=` test predicts its true arm: `!(a == b)` against `a != b`

Family: 4.2

**Symptom:** on arm64 the original places the block an `if (x != c)` (or the last operand of an `&&` chain ending in
a float `!=`) leads to out of line, branching away on `b.ne`, where ours falls into it; or an `a == 0.0f || ...` test
ends in `b.eq`/`b` where the original has `b.ne`/`b` to the same two blocks. The rest of the function can differ only
through that: a spill reload in another block, other block frequencies. `-debug-only=block-placement,branch-prob` on
the arm64 debug compiler shows our branch at 62.5% towards the block the original treats as unlikely.

**Try:** spell the test so that clang's true successor is the block the original prefers: `!(x == c)` instead of
`x != c`, `!(type == T && x != 0.0f)` instead of `(type != T || x == 0.0f)`. LLVM 5's floating-point branch heuristic
predicts the true successor of every float equality test, `oeq` as well as `une` (`CmpInst::isTrueWhenEqual` is
false for `FCMP_OEQ`, so `calcFloatingPointHeuristics` takes `isProb = true`; only `ueq` is the other way), and
`!(...)` makes clang swap the branch's successors. InstCombine only canonicalises `one`/`ole`/`oge` branches, so the
shape survives. `CAutomobile::ProcessControl` (#1909): the `bForceStatic` ratio test `!(m_aRatioHistory[3] == 1.0f)`
(the columns show `!(` two columns before the load) and the plane/heli throttle tests.
