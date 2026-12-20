# 2026-11-06: TaskJumpFall and TaskGoTo closing pass (#1643, #1642)

**Done.** TaskJumpFall.cpp: `IN_AIR_PUSH_FRAC` placed, ProcessThrust's minus moved to where the line table puts
it, the vault/nozzle tweak floats made function-scope statics, event priorities, climb heights and the falling
loop constants by name, comments; dwcmp now lists location-list hints only, cuenums 43/43 enums and 10/10
constants. TaskGoTo.cpp/.h: the four SetUpIK copies reshaped to the original's early returns and locals, Serialize
helpers' entity saves through `GetIsTypePed`/... with the DWARF's names, AchieveHeading's constructor through
`SetHeading`, the DWARF's locals and `CreateSubTask` calls in a dozen functions, `QT_SHELTER` for the shelter
attractor, `MIN` and an `if` for the sphere radius: dwcmp 75 -> 36 functions with differences (most of the rest
loclist hints, templates and the static initializer).

**Learned.**
- **A location list shows a reused local.** CTaskSimpleInAir::ProcessPed's `fFwdSpeed` is described by the same
  register before and after the push force is computed: the original writes `fFwdSpeed = (X - fFwdSpeed) *
  pPed->m_fMass;` and passes `fFwdSpeed` on. With the line's columns (the `-` at 68) that gave the 50-character
  `X`: `IN_AIR_PUSH_FRAC*CTaskSimpleJump::ms_fMinJumpSpeed` (0.5 * 0.1 = the 0.05 we had as a literal).
- **Columns also say where a unary minus is not.** ProcessThrust's line 3987 has `m_fMass` at column 46, exactly
  `pPed->ApplyMoveForce(vecDirn*fForce*pPed->m_fMass` at three tabs: the minus is on the line before
  (`vecDirn = -pPed->m_vecMoveSpeed / ...`; InstCombine sinks the fneg to the end, so the bytes are the same).
- **Static locals declared in a block show at function scope** in this LLVM's DWARF (`dwcmp --scopes`: "original
  depth 0"), with no location when GlobalOpt folded them. A `float` local the original lists at depth 0 with no
  location while ours sits in a block with a constant location is a `static float` there.
- **An enum name in a shared inline can add the enum to another unit's DWARF**: `CTaskComplexClimb()`'s
  `CTaskComplexJump(1)` stays a number (script10.cpp's CU lacks the enum; cuenums showed it as "only in ours").

**Next.** #1642: the SeekEntity template's functions (CreateSubTask/ControlSubTask/Clone/Serialize, its
`eCEntitySeekPosCalculator`), CPatrolRoute's `CAnimNameDescriptor::From/Clear`, the static initializer order,
FollowPatrolRoute::GetSubTaskType's `iRouteTraversals`, SlideToCoord::MakeAbortable's constant `b`, the WanderCop/
Medic destructor and Clone calls, the two AvoidOtherPedWhileWandering const locals, `MAX_NUM_ROUTE_ELEMENTS` and
`ABA_FLAG_*` (no use found), and a full line-by-line read of the functions not touched here.
