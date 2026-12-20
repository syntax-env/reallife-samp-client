# 2026-11-30: names for the constants in PedAttractor and Floater (#2815)

## Done

- `PedAttractor.cpp` (3, ours): the move state queued peds walk to their slot at (`4`, `PEDMOVE_WALK`'s value,
  kept a `#define` because the original's unit doesn't list `eMoveState`), the per-place wait when the queue moves
  up, and `CPedShelterAttractor`'s displacement count.
- `Floater.cpp` (2, ours): the ped floating depth range and the 3 by 3 water sample count.
- Both builds identical; `cuenums --brief` gains no "only in ours".

## Learned

- What's left in these directories is mostly timers and blend rates passed to task constructors, per-model tuning
  tables keyed by model ID (`Floater.cpp`'s, left for #2817) and `TaskSeekEntity`'s one "only in the original"
  (`CTaskComplexDriveToPoint`'s mode enum), which has no matching literal in the unit's own code.
