# 2026-11-13: PC forms for rendering, world and HUD (wave 20: #2414, #2422, #2423, #2429, #2433, #2434, #2435)

**Done.** Checked every PC 1.0 form the seven issues name against Android's binary, one at a time, on both builds
(`funcdiff` armv7 and arm64, `dwcmp -a --types --inlined --scopes --loclists`, `lines.py --cols` against the
original's rows), then `make` and `make ARCH=arm64` identical with all of them in.

- Adopted (same bytes on both builds, DWARF the same or closer, and the original's line table often for it):
  `COnscreenTimer::ProcessForDisplay`'s stepping counter pointer (the original's `loop` const 0 and `pTempCounter`
  `r4+0x40` locations now match); `Interior_c::CalcExitPts`'s dead `link1 = 1`; `MakeGradientRaster`'s static colours
  (the original's `startColor`/`endColor` sit at function scope with no location: clang 5 puts a static local in the
  subprogram, not its block), its `(float)(endColor - startColor) / Height` added each line and its `Height < 1`;
  `ClipRadarPoly`'s `prevClip` before `num++` (line 3438 is the second statement) and corners copied with `num++`
  (`num`'s `=1` location now matches); `ScanWorld`'s shift loop to `NumPoints - 1` with the decrement after (the
  `subs` is on the `for` line's `-` column); `DrawTriPlants`'s alpha as `if (dist < farDist) srcAlpha; else {...}`
  (the original's alpha block starts six lines after the test); `CPlantMgr::ReloadConfig`'s links as an if/else each
  through the arrays (rows at the `if` columns, the stores without rows of their own, as in the original);
  `CSkidmarks::Update`'s second `NumPoints` read through `pSkidmark`; `CalcColoursForPoint`'s twelve `*= DarknessMult`
  (the original's `Interpolate` is 21 lines after `DarknessMult`); `PossiblyRemoveVehicle`'s last `return;`;
  `GetIsLineOfSightClear`'s `NextYTile > CurrentYTile` in both column loops; `VolumetricCloudsRender`'s
  `alphaCloud == 0 || fCloudDistance > max` with the arms swapped (the `||` column fits, the `&&` doesn't);
  `RenderBottomFromHeight`'s `Offset1`/`Offset2` constructors; all of `C3dMarkers::PlaceMarker`'s forms (the first
  search loop is at one tab, so the type test returns early; the merged `m_bIsUsed` store is a line-0 row, two
  copies; the size `vadd` has its own row); `CBulletTraces::AddTrace`'s y = up, z = forward (the inlined
  `operator-`/`operator*` rows take the y component's column in the original).
- Kept Android's (PC's form changes Android's bytes or DWARF; a one-line note for the PC port where it helps):
  `MakeGradientRaster`'s `y <= Height` and right end at `Width` (logic: `adds r4, #1` and `Width` converted as is);
  `VolumetricCloudsRender`'s `fDist` ahead of the test (moves it out of its block: `dwcmp --scopes`) and its
  `n > 0 &&` (20 bytes armv7, 4 arm64 without it); `StoreShadowForPole`'s `-(Length * 0.5f) * sun` (12 bytes armv7,
  4 arm64; Android multiplies the positive half length and subtracts).

**Learned.** Forms with the same bytes are still told apart by the original's line table: a statement's line offset
inside a block, an operator's own row against a folded one, a line-0 row where two copies merged. The quotient case is
added to `docs/symptoms/add-of-a-negative-product-takes-the-mul-column.md`. `ProcessForDisplay`'s timer as a loop of
one (also in the PC source) is 56 bytes off on Android, so it stays without a loop.

**Next.** Nothing left in these seven issues.
