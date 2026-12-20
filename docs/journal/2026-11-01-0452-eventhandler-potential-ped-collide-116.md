# 2026-11-01: EventHandler, ComputePotentialPedCollideResponse (#116, 147 → 148 of 153 by funcdiff)

**Done** (`wip/Code/EventHandler/EventHandler.cpp`):

- `ComputePotentialPedCollideResponse` matches. Two source changes, both from the DWARF and the binary:
  - `if (pOtherPed == NULL) return;` instead of wrapping the body in `if (pOtherPed)`: the DWARF has `iMoveState` and
    `iTaskType` at function scope (no lexical block), and the switch's column (5292:2) is one tab. Same code.
  - the gang-leader test goes through the flag: `if (iMoveState >= PEDMOVE_JOG && bMovingTarget)`, then
    `if (bMovingTarget && pGangLeader)` after `pGangLeader = pTaskGangFollower->GetLeader()`. That is the original's
    second `cmp sb; beq` / `itt ne` pair (the line-less `cmpne`/`beq` are the second half of a split `&&`).
    Symptom `pointer-retested-through-its-bool-flag.md`.

**Learned**

- How it was found: IR surgery. Adding the redundant test as a separate branch gave the original's block but not its
  layout (the avoid case's head placed before the shove case: a block-placement tie, `selectBestCandidateBlock`
  takes the first of equal integer frequencies, here 51 and 51 with the shove block queued first). Switch `!prof`
  weights fixed the layout but reordered the dispatch compares. Writing the inner branch as `and (icmp ne p, null),
  (icmp ne leader, null)` with the load before it (`-disable-llvm-passes`) matched outright (idiff 1.000), and 64
  source variants of the flag/pointer tests found the ones that keep it (all test the bool in the outer `if`).
- `ComputePedCollisionWithPlayerResponse`: the control flow is the original's; the one extra tail merge (2262's
  `Say; LookAt; if (sameGang)` into 2161's) follows from register allocation: the original's 2161 copy reloads
  sameGang from sp+0x3c, its 2262 copy has it in r4, so the copies differ. The entry block already differs:
  the original schedules the bBudgeOutOfWayOfPlayer compares after the first `FindTaskByType` call, keeps `this` in
  sb and spills pOtherPed to sp+0x40; ours spills `this`. Not solved.
- `ComputePersonalityResponseToDamage`: the original's five FleeAnyMeans copies load the seven statics in five
  different orders (ours: one order), so its tails merge differently; the sl/sb swap of this/pInflictor follows.
  Not solved.
- #995 (FakeRefGet): the original's `if` at 4149 heads the chance chain (4151 and 4157 are `else if`). A dead
  `if (!bAchieveHeading) <stmt>;` there (bAchieveHeading is the DWARF's constant 1 and otherwise unused) with plain
  assignments or a `return` changes nothing: it's folded before SROA. The body would have to take fDiveChance by
  reference; still unknown, the FAKEMATCH stays.

**Next:** PersonalityResponseToDamage's per-copy schedules; PedCollisionWithPlayer's entry-block schedule and spill
choice (`-debug-only=regalloc` against the original's spills); then the unit can move to `src/`.
