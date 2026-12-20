# 2026-10-31: Physical.cpp: CanPhysicalBeDamaged matches; AttachEntityToEntity traced (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 51/55 to 52/55.

- `CanPhysicalBeDamaged` (was -2): each "shot at" case is `if (pBeingShotAt) *pBeingShotAt = true; break;` (not
  `{ *p = true; return true; }`), and the flamethrower case sits where the line table has it (6060, between bullets
  and explosions). With `return true` in the case the stored and returned 1 are one DAG constant; with `break` the
  original's second `movne r0, #1` comes from the post-RA tail duplicator copying the `return true` block into the
  store block, which it skips for a fall-through predecessor, so the case order (the layout at the Control Flow
  Optimizer) decides it. Symptom file `stored-true-and-returned-true-share-one-mov.md`.

**Learned (debug traces):**
- `AttachEntityToEntity` (both, -2): `-print-after-all` shows `B && C` (pEnt's bInfiniteMass, then
  `!bHangingPhysics`) become `and i1` at the first SimplifyCFG after EarlyCSE (FoldBranchToCommonDest): EarlyCSE has
  turned the hanging test into one `and` + icmp of the flags word reloaded at 5563, one bonus instruction, so it is
  speculated into B's block; Reassociate then puts it first. The original's `ldrb` for pEnt's flags is
  `TargetLowering::SimplifySetCC`'s load narrowing, which needs the `and` to have a single use. IR surgery (splitting
  the `and i1`, swapping it, or a separate `icmp eq` branch) fixes the order but not the `ldrb`: `-debug-only=isel`
  shows a dead second setcc on the `and` (SelectionDAGBuilder rebuilds the condition for the branch) at the moment
  `visitBR_CC` tries to narrow. So the original's hanging test wasn't a foldable block at that SimplifyCFG; no
  spelling of the condition tried (`== false`, `== true`, `!= false`, `== 0`) changes it.

**Next:** AttachEntityToEntity (find what keeps C a separate block: a reload, another block), ApplyCollision(CEntity*)
(scheduling), then the undrafted functions.
