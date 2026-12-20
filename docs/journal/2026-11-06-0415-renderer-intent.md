# 2026-11-06: #1600, the line-by-line intent read of Renderer.cpp

**Done:** the whole file, starting from dwcmp's differences. Against the baseline, armv7 goes from 10 functions with a
difference and arm64 from 9, to none on either. These came from the location lists and scopes:
`RenderEverythingBarRoads`' boat block is `bPutInBoatList`, `false` at its declaration, set for a boat by its camera
and alpha tests and otherwise from `bForceFullWaterCheck` (`camMode` and `bUnderwater` were ours);
`RenderFirstPersonVehicle` has a single exit and sets `bDontDrawWindows` in the Uzi's `if` with its render state;
`GetBufferID` tests `m_pRwObject` before declaring `atomic`; `ScanSectorList`'s `i` starts at 5 at its declaration and
`bPriorityEntity` is assigned from `bPrioritySector`; `ScanBigBuildingList`'s is unused, with no initialiser;
`ScanSectorList_ListModels` is a `while (i--)` like its sibling, not a `for`; `ScanSectorList_RequestModels` declares
`pSector` and `pRSector` at function scope and assigns the repeat sector first; `ConstructRenderList`'s `ratio` is
clamped by an `if` (`MIN` left no constant range); `bAction = true` comes after the block's stores.

The columns dropped the `*(CVector *)&` casts: `frustumPoints[5] =` has its `=` at column 19, so the assignment is
plain, and `ms_vecCameraPosition = pMatrix->pos` too. `SetupEntityVisibility`'s fade test is `LOD_FADE_LENGTH`: the
multiply is at the column right after the `+`. The unit's `TEST_BASE_LIGHTING_VAL` (0.05f, file scope, line 1018, found
by `tools/cuenums.py`) is back: line 1118's `+` at column 66 and the call at 94 put it first,
`TEST_BASE_LIGHTING_VAL + MultNorm(..., 1.0f - TEST_BASE_LIGHTING_VAL)`. The frustum tests are `RwMatrixGetAt(pMatrix)->z`
(the load's column, 29, and 30 for `pMatrix2`), and `RequestObjectsInFrustum`'s is `<= 0.0f` with the near corners first:
that order alone took `f`'s location out of the inlined `operator*`. Function comments added where they were missing, and an `// original
bug:` in `ScanSectorList_ListModelsVisible`: it advances past a list only if that list isn't NULL, so outside the map
the repeat sector's lists aren't reached.

**Learned:** on the boat block, the flag's load and the alpha compare both sit on the `if (bPutInBoatList)` row (661:7),
which is what told it apart from an `if` over the three conditions: with `if (...) x = false; else x = true;` the compare
stays on the condition's own line. Line 654's columns fit the spelling `GetLookDirection()!=LOOKING_FORWARD`, no spaces
(`!=` is at 103 and `&&` at 121). The symptom file for const locals gained the cases of a value from another variable
and of the assignment's position in the block.

**Unconfirmed:** the boat's `else` could be spelled in other ways: `if (!(...))` under the `if`, an empty body with an
`else`, and the `!= BOAT` order all give the same bytes and rows. The tunnel flags and vehicle model numbers stay
numbers, for the reasons in the issue. `RequestObjectsInDirection` ignores `flags`, noted in a comment but not marked as
a bug, since nothing shows what was meant.

**Next:** nothing in this file.
