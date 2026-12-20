# 2026-10-31: EventHandler traces (#116, 134 → 138 of 145)

**Done** (`wip/Code/EventHandler/EventHandler.cpp`, stacked on #961):

- `ComputeSpecialResponse` matches: `TASK_COMPLEX_KILL_CRIMINAL`'s `= NULL` case goes between KILL_PED_ON_FOOT and
  SMART_FLEE_ENTITY (the four lines 6421-6424), not after the last case. The traces: the pre-RA schedule of the
  Run/Sprint blocks is the same in ours, in a two-line test function and in an inline `Clone` that matches (so it was
  never the cause). `-debug-only=branchfolding` showed the real one: with the `= NULL` case at the switch's end,
  the first round merges it with TASK_NONE's, the exit's layout predecessor becomes ArrestPed's block, and the
  second round merges the five `str r5` tails into it (`ProfitableToMerge`'s fall-through rule). The original's
  `movs r0, #0` has no line, as two merged copies give, so the two `= NULL` cases stay separate (one shared label
  also matches, but contradicts that and the line numbers). Symptom
  `null-case-position-decides-which-store-tails-merge.md`.
- `ComputeKnockOffBikeResponse` matches: the line table puts the dead branch (5490-5509) before the alive one
  (5511-5535), so it's `else if (m_pPed->m_nHealth <= 0.0f) { dead } else { alive }`. The drowning arms' line-less
  stores are SimplifyCFG's sunk store copied back by early tail duplication (ours does that too); ours then merged
  them again because the moved dead-drowning arm became the layout predecessor of the code after the chain. Symptom
  `else-if-arm-order-unmerges-a-duplicated-store.md`.
- `ComputeVehiclePotentialCollisionResponse` matches through a FAKEMATCH (cleanup issue #995): `-debug-only=regalloc`
  shows the greedy allocator taking fDiveChance's phi range (816 slots) before randNum's (784), as the arms'
  constant loads come in the reverse of the join's phi order. Reordering the phis in the IR proves the original's
  order (fDiveChance first, then fNoAvoid, fStep, fCentre), which `tools/m2rorder.py --search` can't make from
  the first SROA batch; passing fDiveChance by reference to an inline function (a later batch) does. The function
  is unknown. Symptom `phi-order-from-a-later-sroa-batch.md`.
- `ComputeVehicleDiedResponse` follows (only its branches into the draft differed).

**Learned**

- `ComputePotentialPedCollideResponse`: the original tests the gang follower twice (a `beq`, then the GetLeader load
  predicated `itt ne` inside pGangLeader's lexical block, which starts at the `itt`), and its switch is at one tab
  (5292:2), outside `if (pOtherPed)`. An early return, bMovingTarget in the condition or a select for pGangLeader
  give the same code as before.
- `ComputePersonalityResponseToDamage`: the FleeAnyMeans copies that ours tail-merges load their globals in other
  orders in the original (per-copy DAG schedules), and this/pInflictor swap sl/sb from the prologue on. Not traced.

**Next:** the original's construct behind fDiveChance's late promotion (#995); PotentialPedCollide's double test;
PersonalityResponseToDamage's per-copy schedules; ComputePedCollisionWithPlayerResponse.
