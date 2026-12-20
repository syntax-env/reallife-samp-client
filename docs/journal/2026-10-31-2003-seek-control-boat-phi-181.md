# 2026-10-31: CTaskComplexSeekEntity<T>::ControlSubTask matches, from the debug compiler's traces (#181)

**Done:** `CTaskComplexSeekEntity<T>::ControlSubTask` (`src/Code/Task/TaskSeekEntity.h`) matches in every copy that
was the original's size: the 8 in `savegame_overlay` and the ones in `script8`, `script9`, `script10`,
`EventHandler`, `TaskGangs`, `TaskAttack`, `train` and `TaskSeekEntity` (Standard). The fix is the boat test's shape:
each branch casts its own `pVehicleStandingOn` and keeps it only if `GetBaseVehicleType() == VEHICLE_TYPE_BOAT`,
instead of one `if (pBoatStandingOn)` check after both. `script9` still has `ProcessCommands1600To1699`; moved to
`src/` as a test, `savegame_overlay` doesn't link identically yet (13 `::Serialize` COMDAT copies inline
`AddDataFence`, which it defines; its first comment says more). (**Corrected** in
`2026-10-31-2028-savegame-overlay-in-src-152.md`: those copies are discarded ones and inline `AddDataFence` in the
original too; the link differed from an unexported `ShowSaveLog`.)

**Learned:** with the assertions-enabled compiler (`-debug-only=isel,pre-RA-sched`, `-print-after-all
-filter-print-funcs=`):
- `VTOUIZS` really is `UnmodeledSideEffects` (its flags in `build/clang-r15c-build/lib/Target/ARM/ARMGenInstrInfo.inc`).
- Our block's DAG chains all four stack-argument stores to `ADJCALLSTACKDOWN`, whose TokenFactor waits on the weapon
  load path, so the stores' depth (60) is always above the `VTOUIZS`'s (52): `BUCompareLatency` keeps choosing the
  stores and the `vcvt` lands before `ADJCALLSTACKDOWN`. The pre-RA load/store optimiser then only gathers the four
  stores (no `strd` yet); the post-RA one pairs the adjacent ones. No IR order inside the block changes the depths.
- The only way left was register pressure: `hybrid_ls_rr_sort` defers a node whose operands would bring GPR pressure
  to the limit (9). Keeping one more GPR live across the call by IR surgery (any value) gave exactly the original's
  `movw/movt; ...; str [sp,#c]; vcvt; str [sp,#8]; mov r1, r8; vmov r0, s0; strd`.
- The extra GPR in the original is the boat pointer: ours had two phis for it (`CVehicle *` for the matrix and
  position, `CEntity *` for the call) because InstCombine's `optimizeBitCastFromPhi` rebuilt the phi chain in the
  call's type when the incoming values were single-use loads. Making the call use the `CVehicle *` phi matched; the
  per-branch source shape gives that. The DWARF supports it: `pVehicleStandingOn` is declared on line 574, two lines
  after the else-if's condition (572), and the first branch's copy left no DIE (tail-merged).
- Lines 613/616/617's odd columns are mixed indentation (6 and 7 tabs against 618's 9), not a different shape.

**Decided:** the per-branch shape is evidence-backed (DWARF declaration line, one surviving DIE), so no FAKEMATCH.

**Next:** the `ControlSubTask` copies that still differ (1740/1716/1772 bytes in `TaskSeekEntity` (XYOffset),
`PedGroup` (Standard) and `TaskGoTo` (FixedPos)) are COMDAT copies the link discards: the original's linked ones come
from `script10` (Standard) and `savegame_overlay` (XYOffset, FixedPos), which match now. They are probably larger
because those units define the calculator's `ComputeEntitySeekPos`, which then inlines (**unconfirmed**, and not checkable
against the binary, which keeps no discarded copy). Symptom file: `docs/symptoms/bitcast-phi-chain-lowers-call-arg-pressure.md`.
