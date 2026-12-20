# EventHandler closer pass (#116)

## Done

- `wip/Code/EventHandler/EventHandler.cpp`: one more function matches (`tools/funcdiff.py`: 119 → 120 of 132).
  `ComputeVehiclePotentialPassiveCollisionResponse` (130 bytes) matches with `if (!m_pPed->m_nPedFlags.bInVehicle
  && pTaskActiveSimplest)`: the columns put the condition's start at the `!` and the bitfield read at
  `bInVehicle`; the original's machine code still tests pTaskActiveSimplest first (merged with the vehicle test).
- `ComputePedCollisionWithPlayerResponse` checked against the binary block by block. The draft's control flow, its
  calls and the bPedShouldAvoidOtherPed values (the ones the last session marked as guesses) are the original's. The
  calls differ by one tail-merged LookAt (the original keeps four). The idiff ratio stays low (0.34) because register
  allocation differs from the prologue on. The draft's first comment has the details.

## Learned

- With the original's messy indentation, an `if`'s column still gives where its condition starts, and a member
  access gives the member name's column. Together they give the operand order of `&&` conditions that the machine
  code has reordered.

## Next

- ComputePedCollisionWithPlayerResponse: the extra LookAt tail merge (2258/2262 against 2157/2161) and the
  prologue's register choice.
