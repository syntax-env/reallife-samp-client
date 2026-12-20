# 2026-11-14: PC forms, wave 25 (tasks, ColAccel, 2DEffect): #2624-#2628

## Done

Checked the forms in five PC-forms issues against Android's binary. `make` and `make ARCH=arm64` stay identical with
all of them.

- #2624 `CTaskComplexFollowPointRoute`/`CTaskComplexFollowNodeRoute::CalcGoToTaskType`: adopted all four forms. These
  are `int index = m_iProgress;` plus an `if` clamp, `CVector vec_to_current;` assigned on the next line, the sprint
  test as an if/else block, and NodeRoute's early `return`. Same code on both targets. `dwcmp` loses the extra
  `CVector::CVector` call both functions had (`calls-extra`). The rows line up with the original's: the clamp at
  `1610:15 / 1611:31 / 1610:6`, the sprint `if` 13 lines above the stores, and NodeRoute's test on its own line.
- #2625 `CColAccel::cacheIPLSection`: an if/else-if in place of the switch. Same code. The state test now leaves one
  row and then a line-0 row, as the original does (334:5, 0:5). The switch left two (condition column, then switch
  column).
- #2626 `CTaskComplexBeInCouple::GetPartnerSide`: adopted `fEps` declared after `fDist`, as a plain `float`. The
  original's DWARF has it as `float` with a `=0` location list, not a `const float`. Also adopted PC's negated
  `fPlaneDist` (`-DotProduct(...)`, then `+ fPlaneDist`), which gives fPlaneDist no location, as in the original.
  The DotProduct operands go position first: the original's inlined `v1` is in r1/r3. `dwcmp -a --types --inlined
  --scopes --loclists --frame` is now clean. **Not adopted:** `if (fDist >= fEps) return SIDE_RIGHT;`. The select's
  row always lands on the `return SIDE_LEFT;` line, whatever the form. The original's row is two tabs in and two
  lines above the `}`. Android's `if (fDist < fEps) return SIDE_LEFT; return SIDE_RIGHT;`, without braces, gives
  exactly that. PC's form puts the row one line above the `}`. The issue's form puts it one tab in.
- #2627 `CEffectUserList::AddUserByType`: now returns `bool` (`return bFoundSlot;`). Every declaration in both
  binaries' DWARF says `bool`. script9's DWARF now has `bool` too, and its `dwcmp` is unchanged.
- #2628 `CTaskSimpleSetCharDecisionMaker`: the explicit `{}` destructor is dropped. Our `D0Ev` now has an artificial
  in-class declaration and the class's line, as the original has (TaskBasic.h:3178, `DW_AT_artificial`; arm64 too).
  TaskBasic.h's `tools/vtables.py` (65/65) and `tools/virtcheck.py` results are unchanged on armv7. The `dwcmp`s of
  TaskBasic, script10 and savegame_overlay are unchanged apart from a one-line shift.

## Learned

- A `return A; ... return B;` pair that clang folds into a select takes its line row from the return that the
  select's second value comes from. Here that was `return SIDE_LEFT;` whichever order the returns were written in.
  It isn't the `if`'s return. So the column and the distance to the `}` tell you where the `SIDE_LEFT` return is.
- A `CVector x = a - b;` declaration adds an inlined `CVector::CVector` call to the DWARF. A declaration followed by
  `x = a - b;` doesn't. `dwcmp`'s `calls-extra:CVector::CVector` in `operator-` points to that.

## Next

- `CTaskComplexFollowNodeRoute::CalcGoToTaskType` still has two rows the original has at its `if (m_bSlowingDown)`
  (2288:5, 2288:20) where ours has one.
