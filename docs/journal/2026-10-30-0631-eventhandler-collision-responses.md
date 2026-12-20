# 2026-10-30: EventHandler collision responses drafted (#116)

## Done

- Drafted the four collision responses that were missing from `wip/Code/EventHandler/EventHandler.cpp`, working from
  the binary (anno, line table with columns, locals, the DWARF's inlined calls):
  - `ComputeBuildingCollisionResponse` matches (1036 bytes).
  - `ComputePedCollisionWithPedResponse` matches (2740 bytes).
  - `ComputeVehiclePotentialCollisionResponse` is the same size, but two float registers are swapped (see the
    draft's first comment).
  - `ComputePedCollisionWithPlayerResponse` is a rough draft (ratio 0.34). Its branch flags are guesses, written up
    in the first comment.
- `ComputePlayerCollisionWithPedResponse` (drafted, 72 bytes short) now matches. The draft goes from 107 to 110/123
  matching functions. `make` is identical.
- Header edits, none of them used out of line anywhere: `TTaskComplexSeekEntity::GetSeekEntity`,
  `CTaskSimpleGoTo::SetTargetRadius` and `CTaskComplexAvoidOtherPedWhileWandering::SetQuitFlag` are now inline,
  because the original inlines them.
- No FAKEMATCH.

## Learned

- The 72 bytes `ComputePlayerCollisionWithPedResponse` was missing weren't a tail merge. Its move states are `int16`
  members. The original loads them `ldrh` and tests "still" as an unsigned `cmp #1; bhi`. Our `x <= PEDMOVE_STILL`
  needed `ldrsh`, which changed the code and its merging. Written as
  `x == PEDMOVE_NONE || x == PEDMOVE_STILL`, both ped-collision functions match. I extended
  `docs/symptoms/int16-compare-chain-loads-unsigned.md`.
- In the building collision, the original's null-vehicle edge goes through the shared `cmp r6, #0` test, and its phi
  carries the vehicle register. The inlined `GetTargetVehicle` call is on the line before the `if`. Writing
  `seek_entity = pTaskEnterCar->GetTargetVehicle(); if (seek_entity) seek_entity = ...->pDriver;` matched; an
  `if (GetTargetVehicle())` test and a `?:` didn't. New symptom: `docs/symptoms/null-edge-reuses-tested-pointer.md`.
- For a four-way `||`, the column of the first `||` gave the operand order (`killTask || seekTask || enterCarTask ||
  bTryToJump`, with the `||` at column 17 = tab depth 4, `if(` and `killTask`). The original also merges the last
  two tests into an `orr`.
- Several "store NULL" exits (`m_pTaskEventResponse = NULL;`) are real statements in these functions. The
  ped-collision ones instead end on `m_pTaskEventResponse = pPhysicalResponse`.

## Next

- `ComputePedCollisionWithPlayerResponse`: rework the flag logic from the r8/`[sp+0x3c]` values in each branch
  (the first comment lists the copies and their lines), then `ComputeEventResponseTask` (tail calls, and the inlined
  `ComputePedSoundQuietResponse` store).
- `ComputeVehiclePotentialCollisionResponse`: the s0/s2 swap between `randNum` and `|fForwardSpeed|`.
- The unit can move to `src/` once those and the older leftovers listed in the first comment are done.
