# TaskJumpFall: StuckInAir::ControlSubTask's logic, ProcessThrust's frame (#175)

## Done

- `CTaskComplexStuckInAir::ControlSubTask` matches. The stand-still case was nested wrongly: the line table's columns
  (with `if(` written without a space) put the player-pad block inside the `IsPedStuckInAir` then-branch, and
  `SetIsStanding(true)`, `bIsInTheAir = false` and the anim blend-out loop after the pad block, at the then-branch's
  depth; the original's branches confirm it (a ped without player data and a pad without a jump both reach that
  code). So a ped stuck in the air is set standing and has its jump/fall anims blended out every frame, not only on
  a jump: a logic fix for the port. `GetRwObject()` for the clump, as the DWARF has it.
- `CTaskSimpleJetPack::ProcessThrust`: the original's frame (r8-r11, d8-d15) and 1588 against 1584 bytes. From the
  DWARF's inlines and the columns: vecForce is `-Sin * Forward + Cos * Up` with an `if` clamp (no `CMaths::Min`), the
  strafe force starts from `GetRight()`, and `fChange` is initialised with the DotProduct and zeroed in an `if`.

## Learned

- Before the fix, ours kept the flags' address in r8: GVN's scalar PRE of the GEP plus SimplifyCFG's hoist
  (`docs/symptoms/hoisted-field-address-from-gvn-pre.md`), found with the assertions build's `-print-after-all`.
  The cause was the nesting, not the pass.

## Next

- ProcessThrust: the original doesn't keep `&m_vecMoveSpeed` in a register; where the DWARF's `GetMoveSpeed` at
  line 4024 goes is open (every placement tried gives the same code).
- The rest as the draft's first comment says.
