# 2026-11-01: Physical.cpp pass 7: ApplyCollision(CPhysical*) and ApplySoftCollision(CPhysical*) match (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 60/67 to 62/67.

- `ApplyCollision(CPhysical*)` and `ApplySoftCollision(CPhysical*)` (both same size, three `vmul`s with their operands
  the other way round in the ped/non-ped case's `vecForceB`): the force is
  `colPoint.GetNormal() * -(fImpulseMagnitudeB / MassMultB)`, the negation outside the quotient instead of on
  `fImpulseMagnitudeB`. The `fneg` is then the multiply's operand, InstCombine orders it second (lower complexity)
  after Reassociate has run, and the vmuls take the normal's component first; the negation itself folds away. Only
  the ped/non-ped line needs it (2403 and 3299 in the original); the same change on any other `vecForceB` line breaks
  that case. The `/` stays at column 60, and dwcmp's location lists are unchanged. Same mechanism as the Bike pass's
  negated scalar (`docs/symptoms/negated-scalar-times-vector-commutes-its-vmuls.md`, PR #1132), here a negated
  quotient.

**Learned (AttachEntityToEntity, still -2 bytes each):** **Corrected in 2026-11-01-2305-physical-pass8-and-term-columns.md: 5566:23 is the `&&` after `GetIsTypeObject()`, the type test comes before the hanging test, and both overloads match.**

- The original's columns fit `pEnt->GetIsPhysical() && <pEnt's bInfiniteMass>` on 5565 and
  `\t&& !m_nPhysicalFlags.bHangingPhysics && GetIsTypeObject())` on 5566: pEnt's test branches at 5566:2 (the `&&`
  starting the line), the hanging test at 5566:23 (its member's column, the icmp's location).
- In ours the hanging test's block is `and`+icmp after EarlyCSE (its load forwarded from the 5563 reload), so the
  SimplifyCFG after EarlyCSE folds it into an `and i1`, and Reassociate's `canonicalizeOperands` puts the
  lower-ranked hanging test first. In the original the hanging test's condition ends up as line 5551's icmp (its
  `ands r1` is reused by the cbnz), which FoldBranchToCommonDest can't fold (the condition isn't in the block): so
  the early fold didn't happen there, which needs the hanging load not forwarded by EarlyCSE. Not found why.
- IR surgery doesn't reproduce it from our optimised IR: an `and i1` swapped, two separate branches or an `or` of
  the inverted tests all give the word load (no `ldrb` narrowing: SimplifySetCC's narrowing needs the `and` to have
  one use, and a dead setcc or an inverted branch's new setcc keeps a second) and if-convert the hanging and type
  tests together. Two separate branches are merged again by ARM's codegen-time SimplifyCFG
  (`ARMPassConfig::addIRPasses`, bonus threshold -1), which only folds a block holding nothing but the compare and
  the branch.
- `ApplyCollisionAlt`'s `nMaybeDoLessBouncyCollision` has five constant ranges in the original (=0 =2 =1 =4 =3),
  three in ours (=0 =1 =4): our 2/3 assignments lose their DBG_VALUEs; the code is the same but for registers.

**Next:** AttachEntityToEntity (find what keeps EarlyCSE from forwarding the hanging test's load),
ProcessCollisionSectorList (+128: the not-touching block 4861-4864 is placed after the flyer test in the original),
the ReportCollision scheduling of ApplyCollision(CEntity*)/ApplyCollisionAlt.
