# 2026-10-31: TaskJumpFall StartLaunchAnim and Launch from the line table

**Done:** chunk #175, stacked on #896 (InAirAndLand `ControlSubTask`): `wip/Code/Task/TaskJumpFall.cpp` goes from
196 to 198 of 206 compiled functions matching.

- `CTaskSimpleJump::StartLaunchAnim`: the RUN and WALK fallbacks are two ifs at function depth, not nested; the line
  table's branch column for the second test (2024:5) shows its depth.
- `CTaskSimpleJump::Launch`: `fJumpUpForce` starts as the ped force and an if raises it (the condition's columns read
  `pPed->IsPlayer() || m_bUsePlayerLaunchForce`); the if/else gave a select. The ground-physical arm is written
  `-fMinJumpSpeed * Sin(...) + ground.x` so both arms begin with the sinf call, which SimplifyCFG then hoists above the
  `m_pGroundPhysical` test as in the original.
- `CTaskSimpleFall::ProcessFall`: rewritten to the line table's depths (`if (!pFallingAnim)` and the 0.8 test after
  the if/else, the stand-up lookups as one `||` condition over 467-468); same code as before (0.811).
- `CTaskComplexInAirAndLand::CreateNextSubTask`: the register swap in the 1.5 compare is unchanged by four condition
  spellings (operand order, extra parentheses, `!= 0`, `!= NULL`).

**Learned:** two symptom files (`fallback-lookups-as-sequential-ifs.md`, `negated-product-first-lets-a-call-hoist.md`).
Branch columns (`tools/lines.py --cols`) were the cheapest lead: each fix here came from a branch whose column put it
at a different depth than the draft's.

**Next:** ProcessFall's tail duplication (the original duplicates the ONBACK/ONFRONT lookups per path), the
CreateNextSubTask register swap (the 1.5 constant is on line 0, col 67), StuckInAir's constructor store order.
