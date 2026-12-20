# 2026-10-31: shared header inlines follow the original's inlined calls

**Done:** ran `tools/dwcmp.py` (the inlined-call comparison of PR #915, run from a scratch copy) over every compiled
object (`src/` and `wip/`), counted its `in CALLER` lines (differences inside an inlined header body) by inline,
and rewrote the bodies with a consistent difference to call what the original's copies record. Each change was
measured alone: `make` stays identical and `build/wip-matching.csv` loses nothing (and gains nothing). Changed:

| Header | Inline | Now |
|---|---|---|
| `Maths/Vector.h` | `CVector::Magnitude` | `CMaths::Sqrt(MagnitudeSqr())` |
| `Maths/Maths.h` | `CMaths::RecipSqrt(n, d)` | `n / sqrtf(d)`: no `CMaths::Sqrt` in any copy (`CVector::Normalise`: one line, 191) |
| `Maths/Vector2D.h` | `CVector2D::Normalise` | after the class, local `MagSqr`, `*this *= CMaths::RecipSqrt(MagSqr)` |
| `Maths/Quaternion.h` | `CQuaternion::Normalise` | locals `lenSqr`, `det` at the top level, early return, no `Scale` |
| `Maths/Quaternion.h` | `CQuaternion::operator=` | `Copy(q)` |
| `Maths/Quaternion.h` | `InitSlerp` | local `fCosT` clamped by an `if` (no `CMaths::Min`), the division in an `if` |
| `Maths/matrix.h` | `CMatrix::Translate(fff)` | parameters `tx, ty, tz` (`this->tx += tx`) |
| `Maths/matrix.h` | `CMatrix::Scale(f)`, `Scale(fff)` | loops over the three axes with a local `i`; `Scale(f)` doesn't call `Scale(fff)` |
| `Templates/Pool.h` | `CPool::GetSlot`, `Delete`, `GetIndex` | read the flag / compute the index themselves (`GetIndex` with a local `index`) |
| `Templates/LinkList.h` | `CLinkList::Clear` | local `pLink`, no `GetNext` |
| `Core/Entity.h` | `GetBoundRadius` | `CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundRadius()` |
| `Core/Entity.h` | `GetIsPhysical`, `TreatAsPlayerForCollisions` | read `m_info.nType` / `nStatus` themselves |
| `Core/Placeable.h` | `SetOrientation(fff)` | local `vec`, `m_pMat->Translate(vec.x, vec.y, vec.z)` |
| `Core/Placeable.h` | `GetRoll` | `if (m_pMat) { float fRoll = m_pMat->GetRight().Magnitude2D(); ... }` |
| `Core/Placeable.h` | `TransformIntoWorldSpace(const RwV3d &)` | the two-argument body written out with a local `v` |
| `Core/PtrList.h` | both lists' `Remove(void *)` | `pNode` at the top level, a `while`, `GetPtr()` |
| `Control/script.h` | `CTheScripts::ReadUInt16FromScript` | `NewVar` and `CopyUnalignedInt16`, like `ReadInt16FromScript` |
| `Task/TaskTimer.h` | `CTaskTimer::Stop` | `m_iDuration = m_iDuration - GetTimeElapsed()` |
| `ModelInfo/VehicleModelInfo.h` | `GetBackSeatPosn` | reads `m_pStructure->m_positions[...]` (no `GetPosnOnVehicle`) |
| `Peds/Ped.h` | `DoesRenderAndPreRenderThroughVehicle` | `GetPedState()` |
| `Peds/PedIntelligence.h` | `GetSenseRange` | `MAX` (no `CMaths::Max`) |
| `FrontEnd/MobileMenu.cpp` | `MenuScreen::PushScreen` (inlined in the unit) | `screenStack.Last()` |

Measured with `dwcmp.py` over the 627 objects of `main` at 743e28b (before rebasing): inlined-call differences 5652 -> 4206, those inside inlined bodies 2176 -> 732, and
functions with any call difference 1892 -> 1367 (`src/`: 913 -> 569). `CVector::Magnitude` alone was 531 calls in
311 functions.

**Learned:**

- `m_iDuration -= GetTimeElapsed();` loses every `StopTimer` in `TaskCar.cpp` (clang evaluates the call before it
  loads `m_iDuration`, so the subtraction comes out `start - now` first); `m_iDuration = m_iDuration -
  GetTimeElapsed();` matches. Added to `docs/symptoms/compound-add-operand-order.md`.
- Accessors that are only address arithmetic (`CMatrix::GetTranslate`, `GetRight`, `GetUp`) leave no inlined-call
  record where they fold into a load's offset, in ours as in the original: `SetOrientation`'s `vec =
  m_pMat->GetTranslate()` shows no call on either side. A record in some copies only (`CBoundingBox::GetBoundRadius`
  in 24 of 34 `GetBoundRadius` copies) means it was called and folded in the rest.
- Line-table columns settle the rest of a body: the `CVector2D::Normalise` and `CQuaternion::Normalise` bodies were
  read from their copies' lines (`x *= det` at column 4 is the `*=` of a one-tab statement), and `CPlaceable::GetRoll`'s
  sign test reads `GetUp().z` (152:22 is the `z`).
- None of these changes moved code: no `wip/` draft gained or lost a function. They are source fidelity (goal 2) and
  clear the noise from dwcmp's reports, so the differences left are the drafts' own.

**Left (not header inlines, or not settled):** `GetThiz`/`NvAPKTell` (`wip/` NVIDIA drafts: the original calls
`NVEventGetPlatformAppHandle` and `NvAPKSize` inside them); `CFont::GetHeight` (font.cpp records no
`ComputeHeight`), `CTaskSimpleDuck`'s constructor (`CVector2D::operator=`, TaskSecondary.cpp),
`CPad::WeaponUsesTargetingButton`/`WeaponUsesAttackButton` (a local `WeaponType` and `CWeapon::GetWeaponType`, Pad.cpp),
`COctTree::empty`, `CMatrix::Reorthogonalise`: unit code, not shared headers. `CPlaceable::GetPosition` and the
`operator*`/`operator-` `CVector::CVector` lines look like alignment artefacts (both sides have the calls). How
`CMatrix::Scale` indexed the axes is unconfirmed (its copies put the `*=` at column 16, 13 characters after two
tabs; our `(&xx)[i * 4 + 0]` doesn't fit it).

**Next:** sweep the unit-level differences above in the drafts that own them; run the same aggregation after header
work to catch new header bodies that differ.
