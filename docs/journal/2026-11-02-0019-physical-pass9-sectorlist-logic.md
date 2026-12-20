# 2026-11-02: Physical.cpp pass 9: ProcessCollisionSectorList's logic from branch targets and columns (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` stays at 64/67; three logic slips in `ProcessCollisionSectorList` fixed (the
function is still 5392 bytes against 5264, `idiff -m` ratio 0.922 -> 0.934).

- The touching test is the entity test's last term, `&& (bIsTouching = pEntity->GetIsTouching(centre, radius))`
  (4266:29; the touching branch is at the `if(`'s column, 4264:7), with the no-collision links cleared in
  `else if (!bIsTouching)` (4861, depth 4). The original sends the failed first tests straight to the next node, which
  needs bIsTouching known true there: the draft resets it at the top of the loop body (the DWARF has it const 1 for
  the whole function; the position is a guess, resetting at the end of the else-if gives the same code).
- The ObjectDamage call and the `bSecondShift` return of the building branch are inside `if (nDone)`: its `beq` goes
  to the next list node in the original. Found by mapping every aligned branch's target through `idiff.py --all -m`'s
  alignment (a throwaway script; `-m` itself doesn't compare targets). With it, the hoisted globals load in the
  original's order and the bSecondShift test is a store block, not pass 8's `bReturnTrueAtEnd |=`.
- Both object-damage tests of the physical branch read the damage effect first, `((CObject *)pPhysical)->
  m_nCollisionDamageEffect && fMaxImpulseB > 20.0f` (4797:35 is the member, 24 characters after `if(`; 4797:60 and
  4816:55 are the `&&`, the folded `and` split again with the impulse test first and its second piece on line 0), and
  both `else if`s read `((CObject *)pPhysical)` (4818:40): the `this`-is-the-object branch tests the vehicle's
  effect (`ldrb [r11, #0x148]`), a copy-paste in the original. Before, ours threaded `effect == 0` past the else-if.
  New symptom file: `docs/symptoms/else-if-retest-not-threaded-reads-another-object.md`; `near-miss-is-a-wrong-branch-
  target.md` extended with the target check.

**Learned (still not matching):** what's left is register allocation. The greedy allocator gives `this` (the
largest hinted range) r4 first; the original has `this` in r10 (and sp+0xbc), &centre in r4, 0 in r5 rematerialised
on the latch edges, all four list pointers spilled, 1.0 and (float)nNoOfCollisions in s30/s17 and 0.3/0.707 loaded
at their uses. Ours keeps the building list in r5 and 0.3/0.707 in s27/s30 (42 `vmov.f32` rotations against 6). The
FP constants' spill weights are all within 1.25e-5..1.7e-5, so the order they lose in is fragile. Blocking pass 8's
`|=` fold with an `asm volatile("")` (experiment only) made things worse.

**Next:** ProcessCollisionSectorList's allocation (find why `this` doesn't keep r4: compare `-debug-only=regalloc`
eviction chains around the hoisted list pointers and &centre), ApplyCollisionAlt's 2/3 debug values,
ApplyCollision(CEntity*)'s report scheduling.
