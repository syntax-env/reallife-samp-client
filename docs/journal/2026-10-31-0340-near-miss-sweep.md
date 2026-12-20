# 2026-10-31: A sweep of today's mechanisms over every near-miss

**Done:** applied the mechanisms found today (#832 empty case labels, #833 mem2reg order, #834 if/else chains, #838
store order, #840 abstract-only locals and duplicated code, #843-#845 function-scope statics and the rest) to every
function that doesn't match, as a mechanical sweep, then fixed the cheap ones. Units with open work were left out
(savegame_overlay, script8/9, TaskCarAccessories, TaskGangs, AEPedSpeechAudioEntity, Init_overlay, EventHandler,
Shadows, Automobile, Vehicle, and the `src/` units #838-#845 touch).

- **Target list:** 582 functions: 505 that don't match in the `wip/` drafts that weren't left out (`make compile`,
  `tools/funcdiff.py` per draft; 209 the same size, 296 not) and 77 `config/nonmatching.csv` rows.
- **Automatic checks**, per function:
  - `tools/idiff.py -n`: 85 have ratio 1.000. Their instructions are the original's and only branch and PC-relative
    offsets differ, so they wait on the layout (an earlier function's size, or the `.text` order).
  - A comparison of the function's DWARF locals in our object (`-g`) with the original's, sorted by declaration
    line. It counts missing, extra and reordered top-level locals, abstract locals of inlined callees we lack, and
    no-location variables before the parameters (function-scope statics, §4.11). 231 agree. 107 miss a local, 93
    have one the original doesn't, 53 order them differently, 229 lack an inlined callee's local and 55 have
    function-scope no-location variables.
    - Most "inlined callee" hits are noise: `CVector(x, y, z)`, `MagnitudeSqr`'s `this` and
      `GetRandomNumberInRange`'s `num` show up in our objects under another DIE.
  - The order of the draft's `.text` functions against the original's (§3: define them in the DWARF's line order).
    It flagged 25 objects. Compare by the original's symbol addresses, not the split pieces' `.text`: the latter gave
    false positives (baimage's `_rwImageOpen`).
- **Examined by hand:** about 85 targets, with the most promising signals.

**Fixed (13 functions now match; `make` identical, no draft lost a function):**

| Function | Unit | What it was | Mechanism |
|---|---|---|---|
| `CBulletTraces::AddTrace` | specialfx (wip) | the DWARF has no `Point1`/`Point2`: each `DotProduct` repeats `*pStart - TheCamera.GetPosition()` | extra local (#840) |
| `CRenderer::AddEntityToRenderList` | Renderer (wip) | no `pModelInfo` local in the DWARF: one expression | extra local |
| `CEventDamage::AffectsPed` | Events (src) | the DWARF's `fDist` has no location; the dot product is tested directly | extra use of a dead local |
| `CHeli::PreRender` | Heli (wip) | `CVector offsetVec(...)` and `GetMatrix() * offsetVec` on the call's line; no `fRotorSpeed` (not in the DWARF) | locals, line table |
| `CBmx::PreRender` | Bmx (wip) | the block local `vecRearWheelColPoint` (line 979) was missing | missing local |
| `CDecisionMakerTypes::HasResponse` | PedIntelligence (wip) | a `while` with `i++` after `index`; one `const CDecisionMaker &` per branch (abstract-only locals) | abstract-only locals (#840) |
| `CTaskComplexSitDownThenIdleThenStandUp::ControlSubTask` | TaskBasic (wip) | the DWARF's `blockIndex`/`pAnimBlock`, the inlined `RequestAnimations`, `m_loaded != true` | locals + `!= true` (#834) |
| `CRenderer::ScanBigBuildingList` | Renderer (wip) | `switch (visState)` with the stream case first (line table); `bool bPriorityEntity = false` in its block | switch shape + locals |
| `RwImageCreateResample` | baresamp (wip) | the line table's early-return chain; the calls in both branches hoist | line table |
| `CCurves::CalcSpeedScaleFactor`, `CalcCurvePoint` | curves (src) | the distances are declared on one line (288, 336); `Time` itself is clamped (`MAX`/`MIN` columns) and `OurTime` is unused | one-line declaration order (#833) |
| `CPlayerPed::MakeChangesForNewWeapon(int)` | PlayerPed (wip) | three functions moved to their DWARF lines: the `.text` order is the original's, and its tail call's offset with it | definition order |
| `CMenuManager::CheckRedefineControlInput` | Frontend_PC (wip) | the controller type is an if/else (lines 2272-2277); **FAKEMATCH (#847)**: the `||` operand order on 2301 | if/else + FAKEMATCH |

**Moved closer:**

- `CTaskComplexDieInCar::CreateNextSubTask` reaches idiff 1.000 with the DWARF's `pNextSubTask`; only the layout is
  left.
- `CAERadioTrackManager::Reset` goes from 0.933 to 0.985 with the DWARF's `int i, i2`.
- `CTrain::ReadAndInterpretTrackFile` goes from 0.918 to 0.968 with `!strcmp(...)`.
- The `.text` order is now the original's in specialfx, batexdb_runtime, nv_apk_file, Bike, train and
  TaskCollisionResponse. The last needed `CreateSubTask` called where the DWARF has it inlined, so that it follows
  its user.

**Learned:**

- **The productive signal is the locals list**, mostly locals the draft has and the DWARF doesn't (a named
  temporary the source didn't have, or a dead local the draft gave a live value), then locals the draft lacks. Of
  the 13 fixes, 10 came from it.
- **Mechanisms with no hits:**
  - `tools/emptycases.py` found no placement on three switches (Planes `PreRender`'s gear switch, whose case bodies
    sit at line 0; `GoToPointAnyMeans::CreateNextSubTask`; `ServiceAmbientGunFire`'s literal pool).
  - `tools/storeruns.py` explained no difference.
  - Function-scope statics (#843) changed no bytes in six tries (Planes `SKIRT_*`, `DOUBLE_WHEEL_POS_MULT`,
    `KillPedWithCar`'s `fScale*`, `ServiceAmbientGunFire`, `PrintChar`'s `ShowLog`, Heli's rotor spin). They only
    matter when a guarded division could be speculated.
- **What's left is mostly register allocation and scheduling** that no cheap shape reached. About 25 of the examined
  targets fall here: Bike `ProcessEntityCollision`'s LSR registers, `handlingMgr`, `boat` `BlowUpCar`,
  `FightingControl::ProcessPed`'s tail-merged block, the r8/r9 swap in `CTaskComplexBeInCouple::ControlSubTask`.
  Most of the others wait on the layout.
- Corrections to drafts' notes: in `AECollisionAudioEntity` the DWARF does have a block-level `pVehicle` (line 114).
  The weapon `Fire*` order in Weapon.cpp can't be fixed until `CWeapon::Fire` is drafted.

**Next:** the 85 ratio-1.000 functions fall as their units' sizes come right. Of the "missing"/"extra" rows, only
about a third were examined; the same check over the rest (the classification is quick to regenerate) is the next
cheap pass.
