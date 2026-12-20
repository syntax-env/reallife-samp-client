# 2026-10-31: The DWARF-locals pass over the rest of the near-misses

**Done:** promoted the near-miss sweep's locals comparison (#848's journal) to `tools/dwcmp.py` (#864), then ran
it over every function that doesn't match, outside the units in open pull requests and `Automobile.cpp`,
`Vehicle.cpp` and `TaskCarAccessories.cpp`. I applied the DWARF's locals to the functions it flagged, one pull
request per chunk.

- **Targets:** 664 functions that don't match: those of the 153 `wip/` drafts (`make compile`, `funcdiff -q`) and
  the `config/nonmatching.csv` rows. 202 sit in units that open pull requests touch and one in an excluded unit, which
  leaves 462.
- **`tools/dwcmp.py`'s signals over those 462:**
  - 280 agree with the original.
  - 61 miss a local, 58 have one the original doesn't, and 40 declare them in another order (111 functions with at
    least one of the three).
  - 83 lack an inlined callee's local. That was 229 before the tool stopped comparing callees' parameters, which
    produced the `CVector(x, y, z)` and `MagnitudeSqr` `this` noise.
  - 9 lack a function-scope static, and 8 have no DWARF.
- **Examined:** about 90 of the 111, by four helpers working on scratch copies (≤10 tool calls each). Left out:
  `script10`/`script12`'s command handlers, `savegame_overlay`'s and TaskSeekEntity's `CTaskComplexSeekEntity`
  template rows (another instance is compiled), `Frontend` `DrawStandardMenus` (872 bytes short), and the
  functions #848 had already tried (boat `BlowUpCar`, `handlingMgr`, `FightingControl::ProcessPed`,
  `BeInCouple::ControlSubTask`, `PrintChar`'s `ShowLog`).

**Fixed (10 functions now match, one through a FAKEMATCH; `make` identical, no draft lost a function):**

| Function | Unit | What the DWARF said |
|---|---|---|
| `_rwImageSetFromRaster4444` | imrascnv (src) | `inPixel` and an unused `pixelAs8888` (lines 508-509) |
| `_rwMatrixIdentityError` | bamatrix (src) | no temporaries; the line table puts each `m->x - 1` on the line before its sum, so the variable is reused |
| `CConversations::DoneSettingUpConversation` | conversations (src) | one `Node` per loop (338, 384, 389); no `Yes`/`No` temporaries |
| `CFont::PrintChar` | font (src) | the Korean/Japanese block's `output`, `styleScale`, `HeightBase` (constants 1 and 32). **FAKEMATCH (#865)**: an extra height local before `GetJIndex` |
| `CTheScripts::UseSwitchJumpTable` | script11 (wip) | `bFound` declared before the `UInt8`s (lines 194, 195); about 100 loop shapes had been tried |
| `CCam::Process_DW_BirdyCam` | Camera (wip) | no `s`: the lerp factor goes into the function's `t` (18233) |
| `CTaskSimpleFightingControl::CalcMoveCommand` | TaskAttack (wip) | no result local: a `return` per branch |
| `CCarEnterExit::IsVehicleStealable` | TaskCarUtils (wip) | `vehicleToSteal` with a local `CVehicle &vehicle`; nested blocks to the end, one `return false` |
| `CTaskComplexFallToDeath::CalcFall` | TaskJumpFall (wip) | block locals `testpt1..4` and the two `bClearAt*Height` flags (1793-1816) |
| `CPedList::BuildListOfPedsOfPedType` | formation (src) | `CPedPool &pool`, `CPed *pPed` at function scope, `Int32 i = pool.GetSize()` |

**Moved closer:**

- `CEntity::IsEntityOccluded` (occlusion): idiff ratio 0.432 → 0.525 without the `Min`/`Max` references.
- `CProjectileInfo::AddProjectile`: 8 bytes over → 4, with the DWARF's `CPhysical *physical` (554).
- `CCover::FindAndReserveCoverPoint` (src): 0.945 → 0.949 with the DWARF's names and function-scope locals.
- `CTaskSimpleClimb::ScanToGrabSectorList`: 0.435 → 0.667 with the block-local `fChangeInForwardPos` (3273), though
  it's now 20 bytes over where it was 8 short. Where the local goes inside its block is a guess.

**Learned:**

- **About one in nine flagged functions fell (9 matches, plus one through a FAKEMATCH, from ~90 examined).** Extra
  temporaries and result locals paid off most (BirdyCam, CalcMoveCommand, DoneSettingUpConversation), then missing
  block locals (CalcFall, IsVehicleStealable, imrascnv). `order:` alone fixed only `UseSwitchJumpTable`: all 24-120
  declaration orders of `StreamZoneModels`, `TestLineBox_DW`, `CCam::Process` and the two Weapon searches changed
  nothing.
- **A missing/extra pair at one place is mostly a rename** (AEStreamingChannel, VisibilityPlugins, pathfind,
  TaskAnims): no code change. The flag is still worth a look, since the DWARF's names are the source's.
- **Applying the DWARF's locals sometimes makes a function worse:**
  - `AnimManager::BlendAnimation`'s `blendOut`: 0.977 → 0.842.
  - `CTaskComplexWander::CreateNextSubTask` without `iSubTaskType`: 0.931 → 0.479.
  - `KillPedOnFoot::CreateFirstSubTask` without `pTargetVehicle`: 0.976 → 0.896.
  - `FollowPedFootsteps::ControlSubTask` without `vLastDir`: 0.998 → ~0.9.

  There, the local is probably right and something else is wrong with it (its type, initialiser or use). These are
  the next leads for those functions.
- `dwcmp`'s `order:` compared same-line locals across blocks (two expansions of one macro, p2resort's
  `SWAPELEMENTS`); it now orders same-line locals only within one block.
- An unchecked lead: the original's `CVector2D` normalisation inlines with a single `MagSqr` local and no
  `invsqrt` (seen through Ped `UpdatePosition`'s inlined-locals signal); ours (`src/Code/Maths/Vector2D.h`)
  declares `sq` and `invsqrt`. It's a shared header, so it needs a full `make`/wipcheck run.

**Next:** the 21 unexamined flagged functions (big gaps: weather `Update`, pickups `Update`, PostEffects
`Radiosity`, pathfind's `GeneratePedCreationCoors`/`SwitchRoadsOffInAreaForOneRegion`, the Ropes statics, Camera
`CamControl`), the 83 inlined-callee-local signals, and the units in today's open pull requests once they merge
(`tools/dwcmp.py` on their drafts).
