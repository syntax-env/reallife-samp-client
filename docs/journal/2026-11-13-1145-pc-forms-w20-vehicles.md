# PC forms, wave 20: vehicles, weapons, physics, camera, peds (#2406 #2412 #2419 #2424 #2425 #2426 #2431 #2432)

## Done

Each form the PC 1.0 build shows was tried in Android's source and checked on both builds (`funcdiff`, then `make`
and `make ARCH=arm64` whole, both identical) and in the DWARF (`dwcmp -a --types --inlined --scopes --loclists`,
`lines.py --cols`, `cuenums.py`).

Adopted (same bytes on both builds, DWARF the same or closer):

- `CPopulation::AddPedAtAttractor` (#2406): `vDiff.FromSubtract(effectPos, pPed->GetPosition())`. The original's
  DWARF has an inlined `CVector::FromSubtract` at 4836, the line after vDiff's declaration; `operator-` was
  `calls-missing/extra` in dwcmp, now gone.
- `CDoor::Init` (#2412): `nDirn + nExtraFlags`. Every call passes constants, so both operators fold the same.
- `CWeapon::DoBulletImpact` (#2419, second item): `pHitPed == pThisPed`. Same bytes and rows either way.
- `CVehicleModelInfo::GetFrontSeatPosn` (#2424): an `if` with two returns. The original's copies have rows at
  352:41 only, and `GetBackSeatPosn` on 353 at 44: the header is `\tconst CVector& Name() { ...` on one line, so
  `{ if(m_vehicleType` puts the member at 41 where `{ return m_vehicleType` would put it at 45.
- `CWeaponInfo::GetSkillStatIndex` (#2425): PC's switch with no default and a dead country rifle case. Same code
  (clang folds the unset path), and the rows fit it exactly: the test on 145, nWeaponIndex declared on 148, the M4
  test on 149 (`if(` column 5) and the end on 168, with the else braced. The old form had a row the original lacks
  (the return's add).
- `CCamera::RestoreWithJumpCut` (#2426): the target set in both inner arms. The original's rows line up with this
  form line for line (+2, +4, +9, +15, +21, +25, +28, +30 from the same-car test); Android's was one line short from
  the second inner arm on.
- `CColStore::RemoveCol` (#2431): `pColModel.GetLevel() == index`. Same bytes and rows; the inlined `GetLevel`
  leaves no inlined-subroutine entry (its load takes the compare's row), so the DWARF can't tell them apart.
- `CPhysical::ApplyCollision` / `ApplySoftCollision` (#2432, items 2 and 3): `vecForceB.z = 0.0f` before the 0.01 test
  and a `return false` after each one-ped branch, in both functions. Same bytes and DWARF. In ApplyCollision the
  original's rows fit both: the 0.01 test is two lines after the z test and the standing-on test three after it
  (`{` on 2503's line, as x and y are on 2504 and 2505), and 7 lines from the second `ReportCollision` to the next
  branch's first statement, one more than Android's form gives with the same braces.

Kept Android's form:

- `DoBulletImpact`'s lock-on target (#2419, first item): PC reads the target first with the hit entity as fallback.
  Same bytes, but the original's DWARF has the inlined `GetWeaponLockOnTarget` on 1579, the line after
  `pTestEntityHealth`'s declaration (1578), with the test's `cmp` row; PC's form puts the call on the declaration's
  line. Noted in a comment there.
- `ApplySoftCollision`'s `TurnMassA`/`TurnMassB` (#2432, item 1): PC's form changes Android's code (0/1 match) and
  gives both locals locations, where the original's DWARF has them with none on both builds. Noted at the
  declaration.

## Learned

- A trivial inline (`GetLevel`) whose only load becomes the compare's operand leaves no `DW_TAG_inlined_subroutine`
  in clang 5's output: such a choice is invisible on Android.
- An inline's call line (`DW_AT_call_line`) separates "call then test" from "declare with the call": `dwcmp` doesn't
  flag a call that moved one line, so check `llvm-dwarfdump`'s `DW_AT_call_line` against `locals.py`'s line.

## Next

- `AddPedAtAttractor` still has `blocks-missing:1` (the original's `pedType`/`pPed` block at 4852-4853), outside
  #2406's item.
