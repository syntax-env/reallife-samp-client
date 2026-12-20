# 2026-11-04: arm64 code differences in Core, Maths and Collision

**Done:** source fixes from the arm64 line table for 12 units of #1808, #1849, #1851, #1858, #1860, #1864 and #1868
(batch B4 of the arm64 triage), each checked on both builds (armv7 stays at every function matching). Functions that
now match arm64: `CColStore::AddColSlot`, `CColAccel::addCacheCol` and `cacheIPLSection`, `CCollisionData::GetLinkPtr`
and `SetLinkPtr`, `CDirectory::Init`, `CStats::GetFatAndMuscleModifier`, `CTheZones::FindSmallestZoneForPosition`,
`CWanted::Initialise`, `Reset` and `ReportCrimeNow`, `CCam::Process_FlyBy`, `CFireManager::GetNumFiresInRange`,
`CFileMgr::Initialise` and `LoadFile`, `CQuaternion::Set` and `Get`, `CTimeCycle::AddOne`.

**Learned:**
- Most were statement order the arm64 line table shows and armv7's didn't need: `CDirectory::Init` and
  `CWanted::Initialise` follow their lines and the columns of each `=`; `CColStore::AddColSlot` calls `bb.Init()`
  (the DWARF has `CRect::Init` inlined at its own line, before the models); `CColAccel::cacheIPLSection` gets
  `pModelInfo` before `pLodModelInfo`; `CQuaternion::Set`/`Get` use the DWARF's locals (`fCosRotation` before
  `fSinRotation`; `Get` works through `*paz` with `saz`/`caz`).
- Columns pin down spellings: `CFileMgr::LoadFile`'s store at 375:20 is `pBuffer[readSize] = 0;` (the clamped
  size is `readSize`, unsigned, so arm64 indexes without `sxtw`); `CWanted::ReportCrimeNow`'s multiplication at
  804:48 is `Multiplier = CMaths::Max(0.0f, m_fMultiplier * 0.3f);` inside the Darkel `if`.
- `CTheZones::FindSmallestZoneForPosition`: `bCheck... == false` instead of `!bCheck...` changes the loop's
  strength reduction on arm64 (another base register).
- `CStats::GetFatAndMuscleModifier`: `GetStatValue(225) + GetStatValue(22)`; InstCombine puts the float operand
  first again, so only the load order shows it.
- `CCollisionData::Get/SetLinkPtr` round to 8 on arm64 and 4 on armv7, from different lines (arm64's two lines
  earlier): a per-architecture conditional in the original, written with `__aarch64__` (macro unconfirmed).
- A memmove where the source assigns a struct: a temporary (`docs/symptoms/arm64-memmove-from-a-copied-temporary.md`).
- `OS_ServiceAppCommand` returns `bool` (both DWARFs); FileMgr.cpp declared it `int`.

**Left (not matching on arm64):** `CColModel::AllocateData` (the size sum's adds are reassociated in ours; the
columns say `size += sizeof(X) * n` with `size = sizeof(CCollisionData)` first, which alone doesn't fix it),
`CCollisionData::CCollisionData` (declaration order of the members matches both builds but contradicts the line
table: bitfields at 34-36 after the pointers' memset; not taken; **corrected** 2026-11-05 (#1999): no contradiction, it
is an initialiser list written in another order, `docs/journal/2026-11-05-0320-fakematch-1999-ctor-cpucount.md`),
`CFire::ProcessFire` (store scheduling of the
merged location), `CFileMgr::ReadLine`, `FindSplinePathPositionVector` (fmul scheduling in the Bezier sums),
`CTimer::Update`, `CTimeCycle::CalcColoursForPoint`, and the bigger units of the batch (World, Entity, Placeable,
QuadTree, Physical, player, Matrix, Collision, Pad, Renderer, Camera, Init_overlay, FileLoader_overlay).

**Next:** the units above; `CColModel::AllocateData` is probably best worked from the IR (`docs/decompiling.md` §5).
