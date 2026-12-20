# carctrl: CreateConvoy and TestCollisionBetween2MovingRects match (chunk #83)

## Done

- `wip/Code/Control/carctrl.cpp`: 131 -> 134 of 138 functions match (`clang.exe`).
  - `CreateConvoy` (1004 -> 1008, matches): `pNewConvoyMember->GetMatrix() = pLeader->GetMatrix();` instead of
    `= *pLeader->m_pMat;` (the same statement as `CreatePoliceChase`'s). The getter's `this` `dbg.value` dangles into
    the vehicle type switch's block and lands between `cmp r0, #0` and `beq`
    (`docs/symptoms/dangling-argument-dbg-value-separates-cmp-from-branch.md`, extended).
  - `TestCollisionBetween2MovingRects` (740 -> 768, matches): the location lists showed `CrossVal` is a temporary that
    takes every computed crossing time (each `MinValN`/`MaxValN` is assigned from it) and `ChangeInDist` holds both
    axes' speeds; the clamp is `if (CrossVal < 1.0f) MaxValN = CrossVal;` on the default `MaxValN = 1.0f`
    (`docs/symptoms/clamp-to-a-locals-default-has-no-constant-location.md`). DWARF identical (`dwcmp --loclists
    --frame`).
  - `PickNextNodeAccordingStrategy` matches as a consequence (its tail call's offset).
- `SteerAICarWithPhysicsFollowPath_Racing` (3416/3420) is still the one function off; the unit stays in `wip/`.

## Learned

- Extends 2026-11-01-2317's finding (merged meanwhile, PR #1173): `SelectionDAGBuilder`'s node orders restart in
  every block (`clear()`), so a `dbg.value` dangling from an earlier block keeps an order from that block's numbering.
  It stops `EmitSchedule`'s walk (and goes before the terminator) only when that order is small: the getter's `this`
  from the start of the matrix-copy block does; IR surgery putting one near that block's end lands mid-block instead.
- `dbg.value`s of the function's own variables on an argument never dangle into another block: `EmitFuncArgumentDbgValue`
  moves them to the entry block. Inlined variables (`this` of an inline) do.
- InstCombine's `eraseInstFromFunction` salvages `dbg.value`s of the bitcasts/GEPs it deletes (`salvageDebugInfo`);
  SROA and ADCE don't (ADCE also drops `dbg.value`s whose scope has no live instruction left, e.g. a getter whose GEP
  LICM hoisted without its debug location). So whether an inline's `this` survives depends on which pass deleted the
  cast: `CreateConvoy`'s leader `SetMoveSpeed` `this` (r11 in the original, none in ours) is still open.
- Racing's size gap is register allocation: greedy (`-debug-only=regalloc`) takes the coerced `Links[TurnsAhead + 2]`
  argument (loop-carried, `bfc`) before `Links[TurnsAhead]` (`bic`; its live range has a one-slot gap) and gives them r4
  and r8; the original has them swapped, and `orr r4, r0` is 16-bit where `orr.w r8, r8, r0` isn't. The four are the
  loop header's phis of the coerce temporaries (`tmp312`..`tmp318`, last argument first); reversing their order by IR
  surgery gives the original's 3420 bytes, so the allocation order follows the phi order (the preheader's
  `IMPLICIT_DEF`s come out in that order and set each live range's start).

## Next

- `SteerAICarWithPhysicsFollowPath_Racing`: a source shape that reverses the coerce temporaries' phis (SROA's second
  batch of allocas: a temporary or local elsewhere in the function that the original has and the draft lacks, or the
  reverse; `tools/m2rorder.py` would need to model that batch), then the five loads after `RemoveOnePathNode`. Once it has 3420 bytes the three
  tail-call functions match and the unit can move to `src/` with Racing in `config/nonmatching.csv` if needed.
