# 2026-11-04: arm64 for Vehicles and Weapons (wave 7)

**Done (#1918, #1916):** three more functions match on arm64, armv7 unchanged (every changed function still matches
there, `make` and `make ARCH=arm64` identical). No unit links yet: `WaterLevel.cpp` goes from 54 to 56/58,
`train.cpp` from 115 to 116/121 (one of its five left, `CTaskComplexSeekEntity<...XYOffset>::Serialize`, is
savegame_overlay's COMDAT copy, which inlines `AddDataFence`: not the unit's own).

- **`CWaterLevel::TestQuadToGetWaterLevel`:** `(I3.z - I4.z) * (1.0f - AlongX)`, each difference before its factor
  (columns: the subtraction at 44, `1.0f - Along` at 90 on lines 1413-1414).
- **`CWaterLevel::ScanThroughBlocks`:** `frustumPoints` is an initialiser, one point per line (2493-2497, every
  point's stores at column 3, two tabs in), with `-pVw->x*farPlane` (operator columns 11 and 28): the original has
  one `fnmul` per negated product, ours had a shared `fneg farPlane` (§4.6's shared-fneg row).
- **`CTrain::SkipToNextAllowedStation`:** `if (Level <= CStats::GetStatValue(181) + 1.0f)` (the level converted
  before the call, as `IsNextStationAllowed` does), with `pEngine`, `PosOnTrack` and `Level` declared where the DWARF
  puts them (3117, 3120, 3127).
- **`CWaterLevel::RenderWakeSegment`** (still differs): the alphas are `(uint8)` casts (arm64 `fcvtzs`, armv7
  `vcvt.u32`: `arm64-float-conversion-sign-shows-the-cast-width.md`). What's left is instruction order over lines
  4880-4926 (the vertex positions).

**Learned:**
- **The arm64 IR round trip needs `contract` on every `fmul`/`fadd`/`fsub`.** clang doesn't parse language options
  for `-x ir` input, so `-ffp-contract=fast` (a `LangOpts` setting that `BackendUtil` turns into
  `AllowFPOpFusion`) is lost and the backend fuses only what the IR flags allow: `tools/cc.sh --arch arm64 --ir`
  gave `CHeli::ProcessControl` 8 bytes longer (an `fmul`+`fadd` where the direct compile has `fmadd`). Adding
  `contract` to every float binary operator in the `.ll` (most already have it; constant-folded and some inlined
  ones don't) round-trips it byte for byte, also through `tools/irfunc.py`. That is probably why the last pass
  couldn't round-trip `FlyingControl`. Worth doing in `tools/cc.sh --ir` or `tools/irfunc.py` (maintainer).
  Unnamed values make phi permutation awkward (LLVM 5 wants them numbered in order): renaming the function's
  `%N`/`; <label>:N` to named values (`%vN`) first lets any instruction move.
- **`CHeli::ProcessControl`** (still differs; `Core/Placeable.h` isn't this batch's, so nothing applied): the IR
  edit that matches is the order of the three phis after the inlined `CPlaceable::GetUp()` (y first). Both DWARFs
  define `GetUp` out of class (declared on Placeable.h:88, defined on 189, an inlined copy's test on 191 and the
  matrix's vector on 192), with no local, and no inlined `CMatrix::GetUp`/constructor left. An out-of-class
  `if (m_pMat) return m_pMat->GetUp(); return CVector(0.0f, 0.0f, 1.0f);` (and `else`, `?:`, `!m_pMat` first,
  member-wise) doesn't change the bytes. What does: a copy of a temporary in the fallback, `return (const CVector
  &)CVector(0.0f, 0.0f, 1.0f);`, `return CVector(0.0f, 0.0f, 1.0f) * 1.0f;` or a named `CVector up(...)` (which the
  DWARF contradicts). None is evidently the original's; all would be FAKEMATCHes in a shared header and weren't
  tried on the rest of the tree. `GetRight` (175) and `GetForward` (182) are also out of class in both DWARFs.
- **`CTrailer::ProcessEntityCollision`** (still differs): the IR edit is the order of `nNoOfTris`'s and
  `nOtherNoOfTris`'s phis (nNoOfTris's first, which armv7 already gets). `tools/m2rorder.py` (run with
  `GTASA_ARCH=arm64`, `--split 17:3`) reproduces the arm64 order: the `CVector` temporary of
  `m_aGroundOffsets[i] = ...GetPosition() - pEntity->GetPosition();` is returned in registers on arm64 (an HFA), so
  the first SROA splits it into three quick-path slices that armv7 doesn't have (its temporary goes through `sret`),
  and the third slice pulls `nNoOfTris` forward (`arm64-only-quick-path-allocas-flip-a-join-phi-order.md`, here in
  the first SROA). Simulating by hand: one or two slices would keep armv7's order, four wouldn't; moving the
  temporary's alloca elsewhere doesn't help. No source found that has two slices. After the phi edit, one more
  difference is left: the else block (`pColData->m_nNoOfLines = 6`, line 745) materialises the 6 before the
  `nNoOfWheelCollisions = 0` phi copy in the original.
- `CTrain::CTrain`: the last stores (lines 202-215) come out in the reverse order of the original's; chained
  assignments for `pLinkedToForward`/`Backward` (one line, 208) and `AutoPilot.CruiseSpeed`/`ActualSpeed` (one line,
  212, inner store first) fit the line table but don't change the bytes.
- `CAutomobile::ProcessControlInputs` (16 bytes longer): block placement duplicates the `GetGasPedal() > 0.0f` test
  into the predecessor that stores the pedal from `s15`; not resolved.

**Next:** Heli (`GetUp` shape: needs the maintainer or the Core batch), Trailer (two quick-path slices, or a second
SROA shape), `RenderWakeSegment` and `TestLineAgainstWater` (scheduling), `train.cpp`'s constructors and
`ProcessControl`, `Weapon.cpp` `DoDoomAiming` (one `ldr` scheduled before an `fmul` of line 3005), `Planes.cpp`
`PreRender`, `Explosion.cpp` `AddExplosion` (the per-type cases compute their `fcsel`s in another order and the
`tst` tests the other bool parameter's register), and Automobile/Vehicle as in the wave 6 journal.
