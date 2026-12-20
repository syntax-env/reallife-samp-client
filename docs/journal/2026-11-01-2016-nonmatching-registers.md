# 2026-11-01: nonmatching.csv register, spill and layout entries

## Done

A pass over the `config/nonmatching.csv` entries whose note is about register allocation, spills, phi order or
block layout (glass.cpp and Entity.cpp left to #1138), starting each from `tools/dwcmp.py --loclists --frame` and
the line table's columns. Five match and left the CSV:

- `CSprite2d::DrawCircleAtNearClip`: the original stores `rhw` twice (the load on line 948, the surviving store on
  953, after the U/V lines); the locals are declared at the top as the DWARF says (`AngleWeAreAt` and
  `NumDegreesEachSection` start as constant 0).
- `CClothesBuilder::ConstructGeometryAndSkinArrays`: the skin loop writes through `pIndices->b0` and `*pWeights` and
  bumps both pointers each iteration (the DWARF keeps `j` in r8; the post-loop advances have no line).
- `CTaskComplexBeInCouple::ControlSubTask`: no `giveUpDistSqr` local; the give-up test is
  `pedPedDistSqr > m_giveUpDist * m_giveUpDist || !pMyActiveTask || !pTheirActiveTask` (columns 21/33 for the
  product, 47 for the null tests).
- `CTagManager::GetNearestTag`: `i` declared at function scope with its load on the declaration line, then
  `while (i--)` (columns 10 and 8 fit `int32 i=ms_numTags;` and `while(i--)`).
- `CClouds::MovingFog_Update`: no `camPos` copy; `posCamera` is the camera position and `MovingFog_Create` gets its
  address (the DWARF has it on the stack), `fNearClip` (unused) and `fDistanceMax = 60.0f` at function scope, `int
  numFog`, and `fDistance` computed at the top of the loop body, before the `bUsed` test (declared on line 2498,
  the test is on 2501).

`CTheZones::FillZonesWithGangColours` is closer but still listed: its clamps are `MIN`/`MAX` macros (columns 33,
56 and 23 on lines 1302-1304 put the macro at each assignment's right-hand side; no inlined `CMaths` calls) and the
gang sums multiply `StrengthOfThisGang * gaGangColoursX[Gang]` (the load at column 37, the `*` at 35); only the blue
table pointer's register is left.

## Tried, no match

- `_rwResHeapRealloc`: `sizeAfter = 0` on its declaration (the DWARF's list starts with 0) changes nothing; the
  absorb path's `add` and the split path's `block->size` store still differ. RW's source is indented with 4 spaces
  per level (store columns 29/32), so tab-based column arithmetic doesn't apply there.
- `RQ_Command_rqSelectShader`: `uniformIndex = -1` and `while` shapes of the pop loop; the `while` forms are 8 bytes
  shorter. The original's single inlined `RQ_PopFromQueue<unsigned int>` (call line 469) covers both the pre-loop
  and the loop-end pop.
- `CPathFind::DoPathSearch`: declaration orders on lines 1708 and 1712 change nothing (421 differing lines).
- `CAnimManager::BlendAnimation`: the DWARF's `bool8 blendOut` (line 539; constant 1, then 0 from the facial test
  on) as a flag around the blend body makes the function 20 bytes shorter in every form tried.
- `CFormation::GenerateGatherDestinations_AroundCar`: the side and length come from three
  `CModelInfo::GetColModel(...)` calls (columns 93/95 and 94/96/172 on lines 589-590, no `ColModel` local) and
  `vOffset` (line 599, no location) is unused, but SideDist and CarLength still swap registers; precomputing
  `CarRight * SideDist` is 24 bytes short.
- `cHandlingDataMgr::ConvertDataToGameUnits`: the DWARF's names (`nCount` const 0, `fThrust`, `fDrag = 100`,
  `fSpeed`), a dead `nCount++` in either place and `MIN` macros all leave the entry block's allocation as it was;
  `while (fDrag > fThrust && fSpeed > 0)` is 16 bytes longer (the original's guard tests only the speed).
- `CTaskSimpleRunNamedAnim::ProcessPed`: column 85 for `1.0f` fits `if (pAnim && m_fBlendDelta > 100.0f &&
  (pPed->GetPosition() - vec).Magnitude() > 1.0f)` with the DWARF's `vec` (ours: `BonePos`); renaming changes no
  code and the load order of the 100.0f compare is still the other way.
- `CSprite2d::SetVertices(int, float *, CRGBA *)`: not tried beyond reading; the line table's columns (756:3, then
  757-762 at column 6) don't fit the macros as written.

## Learned

- New symptoms: `docs/symptoms/store-on-a-later-line-than-its-load-a-repeated-assignment.md` and
  `docs/symptoms/loop-counter-with-a-register-location-means-bumped-pointers.md`.
- The quickest hits came from DWARF locals that ours has and the original doesn't (or the reverse): `dwcmp`'s
  `missing:`/`extra:` lists and a local whose location is a stack slot in only one of the two.

## Next

- `FillZonesWithGangColours`: only the blue table's register is left (the gang loop is fully unrolled).
- The remaining register entries with DWARF hints: `CPopulation::AddToPopulation` (`bMoreCopsNeeded`,
  `bCreateBeachToys` and `bGoAhead` are set in the original where ours folds them), `CPed::KillPedWithCar` (`nUDLR`,
  `bAffectsPed` locations), `CShadows::StoreShadowForVehicle` (`bIsPlayerVehicle` is constant 0 in the original,
  `scale` starts at 1.0f).
