# 2026-11-06 03:20: World.cpp, the structure and intent read (#1604)

## Done

- Read all of `src/Code/Core/World.cpp`. It was already close to the original's shape, so most of the pass came from
  `tools/dwcmp.py -a --loclists --inlined --scopes --types`: most of its differences are gone, on both architectures,
  with the bytes the same:
  - `ProcessVerticalLineSector_FillGlobeColPoints`' `result`/`collided` were swapped (the line table's `result =`
    columns and `if (result)`, `collided` holding `=0 =1`);
  - `RepositionOneObject`'s buoy: initial values, `cCol` and its block (`cCol.GetBoundBoxMax().z`, from the columns'
    width), and the level is a constant, so the ground test's results go unused;
  - `Count`, `ReturnValue` initialised at their declarations, `C` and one `i` at a wider scope, `Temp` without a
    value, `pColData` one block out, `SprayPaintWorld`'s declaration order, `ObTest` never assigned;
  - `CMaths::Min`/`Max` arguments in `TriggerExplosionSectorList` (constant first), `ABS` in `SetPedsOnFire`,
    `SetPedsChoking` and `SetCarsOnFire`.
- Named `CameraToIgnoreThisObject`'s cases (`CAMERA_*`, Object.h's enum), used `CLEAR_REFERENCE` for the two drivers
  and `CTimer::GetTimeStep()`, dropped an `if` that `pColData` makes redundant.
- Comments: the three grids and scan codes, the line walk, `Process`' phases, the tyre and weapon spread tests, the
  fill-globe loop. Three `// original bug:` marks: `LocalStrength` read before it's set (ATM), `nAlpha` unset without
  `bFadeUp`, the repeat sector messages' `120`.

## Learned

- On a file that already matches and reads well, `dwcmp --loclists --inlined --scopes` is the map of what's left to
  read: every difference it listed but the ones below had a plain source spelling, found in one try.
- A `const=0` on a local the code seems to assign is often its initial value alone (`bool ReturnValue = false;`), with
  the assignment's value going untracked.
- Two bools in one declaration can't be reordered freely: `bool bFinishedTaggingThisFrame = false, bHitSomething =
  false;` changes `SprayPaintWorld`'s stack layout, although the DWARF's list has that order on one line. Left as it
  was; dwcmp is happy with the bools' order either way.

## Left

- dwcmp differences that are spelling only and were left: raw `m_nModelIndex`, `m_pRwObject`, `m_nPedType` in the
  original where we use the accessors (`TriggerExplosionSectorList`, `ProcessLineOfSightSectorList`; columns back
  `((CPed *)pPhysical)->m_nPedType`), `GetBoundRadius`'s inner call (a header matter), the `GetSector` calls moved in
  `GetIsLineOfSightClear`, `KeepUsingThisEntity`'s location order, `GetMatrix().GetPosition().x` for `.tx` in the buoy
  (columns only, **unconfirmed**).
- What picked the buoy's level isn't in the DWARF: the comment there says what's known.
