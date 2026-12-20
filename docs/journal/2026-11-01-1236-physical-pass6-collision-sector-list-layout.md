# 2026-11-01: Physical.cpp pass 6: ProcessCollisionSectorList's layout and logic slips (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` stays at 60/67; `ProcessCollisionSectorList` goes from idiff ratio 0.28 to 0.68
(5380 -> 5392 bytes, original 5264) with five logic fixes:

- The list switch has `default: pList = NULL; break;`: the original's out-of-range case loads through a constant
  NULL. Without it the pointer is live around the loop and block placement doesn't rotate the outer loop (the `tbb`
  goes to the end of the function in the original); with it every call is in the original's order but one
  (`docs/symptoms/switch-default-null-rotates-the-outer-loop.md`).
- All six ObjectDamage calls of the physical case pass 50, `WEAPONTYPE_RUNOVERBYCAR`, not `WEAPONTYPE_RAMMEDBYCAR`.
- The KillPedWithCar speed test compares with `0.05f * 0.05f` (0x3b23d70b), not `0.0025f` (0x3b23d70a).
- The impulse maxima are `if (fImpulse > fMax) fMax = fImpulse;`: the load and the `vmax` sit at column 13, three
  columns into the statement (`if(`), and `MAX(fMax, fImpulse)` swapped the vmax operands
  (`docs/symptoms/max-macro-or-if-assignment-sets-vmax-operands.md`).
- Two and-chains follow their columns: `bForceHitReturnFalse && !bSwitchOffCol && nNoOfCollisions > 0` (the merged
  count/switch-off branch at the second `&&`, column 66) and `GetIsTypeObject() && m_nCollisionDamageEffect &&
  fMaxImpulse > 20.0f` (second `&&` at 88, the cast spelt `((CObject *)pEntity)`, 46 characters). Both now test in
  the original's order (Reassociate orders the merged pair by rank).

**Learned:** what's left in `ProcessCollisionSectorList` is register allocation: the original keeps `&centre` in a
callee-saved register and `this` in a stack slot, rematerialises 0 into r5 on every path to the inner loop's latch,
and gives 1.0 a register while 0.3 and 0.707 are reloaded at their uses. Ours keeps the sector list in r5 and the two
constants in registers, which the greedy allocator then rotates through s17-s31 around the physical loops'
SetDamagedPieceRecord calls (46 `vmov.f32` against the original's 9; `-debug-only=regalloc`: the constants' weights
are all ~1.3-1.7e-5, 1.0 is evicted by the split pieces of the 0.707 range). Also left: the first bSecondShift test
becomes `bReturnTrueAtEnd |= ...` in ours (FoldTwoEntryPHINode on the scope's cleanup block at the pre-inline
SimplifyCFG), while the original has a separate store block shared with the second test.

The single-`if` shape for the touching test that the columns suggest (`&& (bIsTouching=pEntity->GetIsTouching(...))`
with `else if (!bIsTouching)`) tests the stale flag when the first tests fail (ours then reads bIsTouching), which the
original doesn't, so the nested `if` stays.

`ApplyCollision(CPhysical*)`'s vecForceB: Reassociate ranks `div717` (BB+4) below the normal's loads (BB+5..7), which
EarlyCSE shares with vecForceA's; the original's order needs the division to rank at least as high as the normal's z
load, e.g. a reload of fImpulseMagnitudeB at the vecForceB line that EarlyCSE couldn't forward but GVN later did.
What would block EarlyCSE there isn't found.

**Next:** `ProcessCollisionSectorList`'s register allocation (start from what keeps the sector list live in ours:
the case-3 `mov r0, r5`), the vecForceB rank, `AttachEntityToEntity`'s -2 bytes.
