# 2026-11-04: arm64, Code/Core second pass (wave 6)

**Done:** `player.cpp` (#1855), `Pad.cpp` (#1852) and `FileMgr.cpp` (#1851) link from source on arm64, each checked
on both builds (armv7 stays at every function matching, `make` identical on both). Their rows left
`config/nonmatching-arm64.csv`. `Crime.o` and `Dummy.o` (#1849) already link with main's tools (rows left for #1950).

- `player.cpp` (12 functions): `GetSpeed` returns through `GetMoveSpeed()` (one load from a `csel`ed base,
  `docs/symptoms/arm64-reference-getter-merges-return-arms.md`). `FindPlayerCoors` tests
  `CWorld::Players[Player].pPed->...` itself on line 1471 (columns 59 and 92 are the `&&` and the second
  `CWorld::Players[Player].pPed->m_pMyVehicle`; the DWARF has one inlined `GetPosition`, no `GetPos`), which also
  fixes its inlined copy in `Process`. `Process`'s taxi loop runs on `Difference` with `Score++` first
  (`docs/symptoms/loop-store-order-decides-tail-sinking.md`). `CPlayerPedData::SetInitialState` follows the line
  table (2374 `m_bStoppedMoving`, 2376 `m_nCarDangerCounter`, 2377 `m_pDangerCar`, 2379 `m_nHitAnimDelayTimer`,
  2380 `m_fAttackButtonCounter`, from the `=` columns; the other flags' lines are unconfirmed, their stores merge),
  which fixes its two inlined copies (`CPlayerPedData`'s and `CPlayerInfo`'s constructors). `Clear`:
  `MaxHealth = MaxArmour = 100;` (`docs/symptoms/memset-goes-before-the-first-unmergeable-store.md`).
  `EvaluateCarPosition`: `AngleDiff = ABS(AngleDiff);` as its own statement (line 1325, column 14; no inlined
  `CMaths::Abs`). `FindObjectToSteal`: `vecTargetPos` initialised on its declaration line (all three operators are
  inlined at 1366) with `pPed->m_pMat->GetForward()` (no inlined `GetMatrix`). `WorkOutEnergyFromHunger`: the
  DWARF's `bool8 stat_changed` (a `bool` tested with `tbnz`, `bool8` with `cbnz`).
- `Pad.cpp`: `AimWeaponUpDown` has the DWARF's `fSensitivity` local (line 4156), computed before the `return`;
  `UpdatePads`'s `else` sets `vecMouseDelta` (line 938) before `bLastLock`; `Clear`'s flags are separate statements
  (columns 15 and 16 at lines 329-330), `bRegainControl` before `bDisableForbiddenTerr`: arm64 merges each pair of
  neighbouring flags into one `strh` placed at the pair's later store, and this order gives both originals.
- `FileMgr.cpp`: `ReadLine` increments `curPos` before `curChar`
  (`docs/symptoms/arm64-increment-order-picks-the-lsr-form.md`).

**Found, not applied** (the issue is held by the coordinator session, #1860): `CTimer::Update` matches on both
builds with the DWARF's local `time` (line 250), `timeElapsed` declared on its own (252) and assigned at 254, and
`oldTimerValue = time;` after the `if (!m_UserPause && !m_CodePause) timeElapsed *= ms_fTimeScale;` (its store is at
line 262, column 16):

    uint64 time = timerDef.GetTime();
    float timeElapsed;

    timeElapsed = time - oldTimerValue;

    if (!m_UserPause && !m_CodePause)
        timeElapsed *= ms_fTimeScale;

    oldTimerValue = time;

**Checked and left:**
- `CFileLoader::LoadCollisionFile` (and very likely `LoadCollisionFileFirstTime` in the overlay): the IR method
  shows the cause. Replacing the frontend IR's `memcpy(&tag, pBuffer, 8)` with an `i64` load and store (whole
  module, full pipeline) gives the original byte for byte: SROA then keeps `tag` as one `i64` (the switch on its low
  half, `tag.size - 24` as `(tag + (-24 << 32)) >> 32`), which adds the register pressure that spills `level`. No
  source tried gives that `i64`: `tag = *(ColTag *)pBuffer;`, `switch (*(int32 *)&tag)` and `*(uint32 *)&tag.tag[0]`
  all split it into two `i32`s. An 8-byte copy that InstCombine turns into an `i64` before SROA sees it (inside an
  inlined helper, which the DWARF doesn't show) or a whole-`tag` use are the leads.
- `CPlaceable::GetUp()` (`CCam::GetCoreDataForDWCineyCamMode`, `MovingFogRender`, `CHeli::ProcessControl`,
  `CTaskSimpleUseGun::ProcessPed`): permuting the three join phis in the optimised IR shows the original wants `y`'s
  phi first (`y, z, x` or `y, x, z`; ours is `z, y, x`). The phis come from `GetUp`'s own body (inlined already
  formed). By `docs/symptoms/mem2reg-phi-order.md`'s rule, `y, x, z` is what mem2reg gives when one quick-path alloca
  comes before the three slices of the return value, i.e. when the return value is promoted in the first SROA,
  together with `this`; ours escapes into the `CVector(0, 0, 1)` constructor call until inlining. Six spellings
  (if/return, else, `!m_pMat` first, a copy, `*(CVector *)&m_pMat->xz`, three floats) all keep `z, y, x`. The
  original's `GetUp` is an out-of-class inline at lines 189-193 (`if (m_pMat)` at 191, `return m_pMat->GetUp();` at
  192:10).
- `CFire::ProcessFire`: the merge test as its own nested `if` (line 999:8) gets past the first difference (the
  `m_vLocation` pointer is then set up in the condition, as in the original), leaving the light's `m_vLocation.z`
  load, which the original does first at line 1028:15 (unexplained). Not applied: the columns don't settle the
  nesting.
- `CWorld::ProcessLineOfSight`: register allocation of the stack `bool` parameters from the start (the original
  keeps `colPoint`/`refEntityPtr` in `x27`/`x28` and spills them); nothing found.
- `Camera.cpp` (26 functions): `CameraVehicleModeSpecialCases`'s DWARF has `speedSqr` with no inlined
  `GetMoveSpeed` (so `pVehicle->m_vecMoveSpeed.MagnitudeSqr()`), which alone doesn't fix the GOT-load order.

**Next:** the `ColTag` copy (`LoadCollisionFile`, `LoadCollisionFileFirstTime`), `GetUp`'s return value, Camera.
