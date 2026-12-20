# carctrl: location-list pass (chunk #83)

## Done

- Ran the new `tools/idiff.py -m` and `tools/dwcmp.py --loclists` (PR #1118) on carctrl's three non-matching functions.
  Matching count unchanged (131 of 138); the draft gained logic and shape fixes the location lists support:
  - `SteerAICarWithPhysicsFollowPath_Racing`: the steering clamps set `bDontAccellerate` (read by the gas test),
    `bTurningIsUrgent` is set when a bend is found; the link-clipping loop runs `C = 5..2` over `Links[C]`.
  - `TestCollisionBetween2MovingRects`: `MinValN = 0`, `MaxValN = 1` are defaults set before each axis's
    `DistFromCentralLine`; `MaxValN = MinValN -/+ ...` in one statement; no `else MaxValN = 1` (the default).
- `CreateConvoy`: the only DWARF difference is the leader's inlined `SetMoveSpeed` `this` (r11 in the original, undef in
  ours); restoring it by IR surgery reproduces the DWARF but not the `cmp #0; beq`. Dangling `dbg.value`s of the
  join block's cross-block values (IR surgery, 14 variants) and a constant one before the switch don't either.

## Learned

- A constant `dbg.value` just before a two-case `switch` lands before the condition's load: the switch's first
  compare is emitted by `visitSwitchCase` with the switch's order, after the dbg.value (`DBG_VALUE` then `LDR`, `CMP`).
- `SteerAICarWithPhysicsFollowPath_Racing` has the same instructions as the original by mnemonic (0.984 aligned): the
  rest is registers and the order of the five loads after `RemoveOnePathNode` (DAG chain/scheduler).
- `TestCollisionBetween2MovingRects`: the original's `MaxValN` has no constant location in the clamp's then-block,
  ours has `=1`; whatever removes it may be what keeps BranchFolder from merging the two clamp blocks (unconfirmed).

## Next

- `TestCollisionBetween2MovingRects`: find a clamp shape without a constant `dbg.value` in its then-block.
- `CreateConvoy`: a source shape that keeps the leader's `SetMoveSpeed` `this` alive (a real use of the
  `CPhysical *` cast in that block).
