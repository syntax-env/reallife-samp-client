# 2026-11-05: CompareRequest's range test without the bitwise `|` (#1381)

**Done**

- `streaming.cpp`, `CompareRequest`: the FAKEMATCH `a < sorted || (b > end | (b < sorted | a > end))` (with
  `(CStreamingInfo **)` casts) is now `a < sorted || a > sorted + numberOfEntries || b < sorted || b > sorted +
  numberOfEntries`, on the `const void *` parameters. It checks a's range, then b's. It matches armv7 and arm64.
- Checks: `make` is identical, the format check passes, and `streaming.cpp` compiles for arm64, where
  `CompareRequest` matches `lib/arm64-v8a` too (funcdiff, 156 bytes). Its line table has the original's rows at the
  same offsets: the first test's branch on the first `||`, the merged branch on the second `||` and then a `0:` row at
  that column for the folded tests.
- `docs/symptoms/or-chain-cast-shared-by-two-terms-stops-the-fold.md` says what fixed it. §4.2's two
  `CompareRequest` rows (folded from the symptom files on main) still describe the `|` workaround; the table isn't
  edited by hand (`docs/symptoms/README.md`), so the next fold should replace them with the new file. The old
  `or-chain-tie-reassociate-leaf-order.md` was already folded and is gone.

**Learned**

- Reassociate (r15c, `Reassociate.cpp:2017`) doesn't linearize `i1` trees, so `LinearizeExprTree` never sees a merged
  `||` chain. It only canonicalizes each `or`'s operands: the lower rank goes first, and a tie stays as it is. The code
  generator then emits the tree's leaves left to right. With SimplifyCFG's `or(or(t2, t3), t4)`, the order you get
  depends on which terms tie.
- The fold needs folded blocks that hold only their compares (FoldBranchToCommonDest allows one bonus instruction, and
  only with one use). A `(CStreamingInfo **)b` cast is one bitcast that both b tests use after EarlyCSE, so it stops
  the fold. Comparing the `void` pointers reuses the entry block's `sorted` and the a > end block's end pointer.
- Earlier rounds had tried all 24 term orders, but with the casts on, so the a-then-b order never folded.
- The original's columns (the a tests' operands 20 characters wide, `sorted+numberOfEntries` written without spaces)
  suggest it had something in front of `a`. A `(CStreamingInfo **)a` cast fits the width and matches too, but only if
  b's two tests are spelled differently from each other (say `b < sorted` and `(CStreamingInfo **)b > ...`). The plain
  form is the natural one.

**Next**

- Other `||` chains stuck on test order: try the term orders again with no casts in the folded terms.
