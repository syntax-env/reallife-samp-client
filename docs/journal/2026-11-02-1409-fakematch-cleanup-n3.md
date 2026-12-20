# 2026-11-02: FAKEMATCH cleanup, follow-up batch N3 (peds, animation, events)

**Done**

- #804 closed: AnimBlendUpdate's non-skinned frame callbacks and the three velocity-extraction functions they inline
  match with every local in the DWARF's order, no FAKEMATCH left in the file. The draft had the names on the wrong
  variables: the inlined `CQuaternion(0, 0, 0, 0)`'s call line is `tempQuat`'s declaration, and `vec` (not
  `tempTrans`) owns the 12-byte stack slot. The per-node outputs are `vec`/`quat` (`Update(vec, quat, ...)`), the
  zero-initialised sums `tempTrans`/`tempQuat`. With those names the DWARF's order gives the slots and registers
  `dwcmp --frame --loclists` expects.
- #995 narrowed, not closed: the chances are initialised at their declarations (`-100`, `0.05`, `0.1`, `0.2`: the
  original's location lists start there), and the stand-in for fDiveChance's late promotion moved out of the real
  test (`randNum < fDiveChance` now) into a dead `if (!bAchieveHeading) ...; else if (...)` at the head of the chance
  chain. That branch accounts for the line table (the chain's first test is an `else if (` at 4151 after two lines
  with no code) and for `bAchieveHeading` (const 1, otherwise unused). Its body is still invented, so the FAKEMATCH
  stays, shorter.
- #1127, #1268: not solved; `Released.` comments list what's new.
- `make` identical.

**Learned**

- Check that each name is on the right variable before reordering declarations: `dwcmp --frame` names the owner of
  each stack slot and an inlined constructor's call line names the variable it initialises
  (`docs/symptoms/swapped-local-names-make-the-dwarf-order-look-wrong.md`). Earlier passes had derived a constraint
  ("the inlined function's allocas must be quat, tempTrans, tempQuat") that was right about the roles but read with
  the wrong names.
- #995: the late promotion doesn't need an inline function. A call in a branch that is only dead after
  `bAchieveHeading` is promoted (an out-of-line `ExtFn(float &)` too) gives the same code. Taking all four chances'
  addresses doesn't. The original has no phi `dbg.value`s for the chances (one constant entry each up to the
  function's end; ours has register entries after the join): unexplained.
- #1127: `-debug-only=branchfolding` (the debug type is `branchfolding`, not `branch-folder`) confirms the tail merge
  gives the shared `strh` to whichever store block falls through into the `m_nStuck == 0` test. The original's
  `movs r0, #1` and the test's `ldrh` have no location, and its `movs r0, #2` has 199:13; ours (the goto) has
  locations on both, so the goto's line table isn't the original's either. A store merged in the IR (a phi of 1 and
  2) takes the location off `movs r0, #2` as well (tried with a local), so that isn't it.
- #1268: none of the functions before line 714 has a relocation to `CPedGroups` or `ms_groups`; the largest line
  gaps there are AddMember's 426-438 (between `RegisterReference` and the `IsPlayer` test) and AddFollower's 201-213.
  Any place or form gives the same code and DWARF.

**Next**

- #995: what leaves the chances without phi `dbg.value`s (promotion after InstCombine's `LowerDbgDeclare`, or by
  GVN): that would also name the escaping use.
- #1127: `docs/decompiling.md` §4.2's `ComputeKnockOffBikeResponse` row (stores with no line row, sunk by
  SimplifyCFG and tail-duplicated back) is the closest known mechanism; try the chain's arms in other orders.
