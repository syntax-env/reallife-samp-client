# 2026-10-30: TaskCarAccessories second pass (chunk #168)

**Done:** `wip/Code/Task/TaskCarAccessories.cpp` from 363/370 to 370/372 matching functions. Wrote the two missing
functions from the binary, both matching: `CTaskSimpleCarSetPedInAsDriver::ProcessPed` (first try, mirroring the
passenger version; `SetEngineOn(true)` inline, status by vehicle type) and
`CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`. Fixed five of the listed differences:
`CTaskSimpleSetPedAsAutoDriver::ProcessPed` (the two flag words stored together are just the inline
`CVehicle::SetEngineOn(true)`), `CTaskSimpleCarSlowBeDraggedOut::SetPedPosition` (`m_pAnim = NULL` after the `if`),
`CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateSubTask` (the anim group chain written 15, 24, then door && 16),
`CTaskComplexGoToCarDoorAndStandStill::CreateNextSubTask` (`WasTaskSuccessful() & (dz < 3.0f)`, columns confirm) and
`CTaskSimpleBikeJacked::ProcessPed` (`!m_pDraggingPed || !pAnim || ...`). `ms_fSmallDistSq` is `0.1f * 0.1f`
(`0x3c23d70b` in `.rodata` and the literal pool), not `0.01f`.

**Learned:**
- `CTaskComplexGoToCarDoorAndStandStill::CreateFirstSubTask`: which `return CreateSubTask(K, pPed)` calls get
  inlined depends on SimplifyCFG's sinking before the inliner. With `-print-after-all`, the first SimplifyCFG keeps
  all fifteen calls (the call after `ComputeRouteToDoor` reloads `pPed`, so sinking a pair needs two phis), and the
  one after mem2reg/InstCombine sinks all fifteen into one call with a phi'd type, which then isn't inlined. The
  original kept the calls at lines 169, 174, 203 and 206 apart (inlined) and merged two groups: the m_iTargetSeat
  paths (non-tail call, the sret temporary of `GetPositionToOpenCarDoor` escapes so TailCallElim leaves it) and the
  passenger's nearest-door paths (tail call, line 266). `-mllvm -simplifycfg-sink-common=false` inlines all eleven
  `new`s (832 bytes), so the original's groups come from the CFG shape at that SimplifyCFG. Candidates for what keeps
  a return apart: a return block with two or more conditional predecessors (sinking bails), or call sites whose
  attributes differ (`isSameOperationAs` compares them; InstCombine adds `nonnull` to `pPed` where a dominating
  reference use is found within the first 20 uses). Not resolved.
- The SlowBeDraggedOutAndStandUp `CreateFirstSubTask` reloads `pHandling`, `AnimGroup` and `m_iTargetDoor` for its
  switch; nothing in the code between could clobber them, so the IR must have had them unavailable (a different
  condition shape at 5201/5210). Not resolved.

**Next:** the two functions above (different sizes, so the unit can't move to `src/` with `config/nonmatching.csv`).
