# Animation closer pass (#119)

## Done

- `wip/Code/Animation/AnimManager.cpp`: 41 → 42 of 44. `BlendAnimation(RpClump *, CAnimBlendHierarchy *, int32,
  float)` matches: the hierarchy test is `GetAnimHierarchy() && GetAnimHierarchy() == pHier` (the original's `cbz`),
  the blend-out test starts with `-delta * GetBlendAmount() < GetBlendDelta()`, and `numAnims` is set to 1.
- `BlendAnimation(RpClump *, AssocGroupId, AnimationId, float)`: 532 → 544 bytes (the original's size), idiff ratio
  0.971: the same blend-out order, the facial test as `if (... != isFacial) continue;` (lines 567 and 569 are at
  the same depth), and `numAnims == 0 && !isPartial`. Only the facial test's polarity is left (see the draft's first
  comment).
- `RpAnimBlendClump.cpp` unchanged (35/37): the two main-association loops if-convert the "new highest" update where
  the original tail-duplicates the latch into it; the machine passes show ours keeps the best association in r0 (the
  return register) and the if-converter takes the triangle, the original keeps it in r2. Assignment order,
  declaration order, `<` vs `>` and `-tail-dup-size` don't change it.

## Learned

- Columns give operator positions, which pin down an expression's operand order (`docs/symptoms/or-chain-order-from-operator-columns.md`).
- The facial test's polarity (`cmp.w r0, #-1; movgt` vs `cmp r0, #0; movlt`) doesn't follow the source's
  `==`/`!=`/operand order: every `!=` form gives the same code, every `==` form changes register allocation
  elsewhere.

## Next

- AnimManager: the facial polarity (an IR experiment: invert `%isFacial` by hand and see what the backend makes of it);
  LoadAnimFile's spill slots.
