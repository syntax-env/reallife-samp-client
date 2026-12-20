# Core closing pass: line-table order of merged stores, early-return locals, FRUSTUM_*

**Done** (PRs #2250, #2255, #2258 and this one): #325 and #396 (naming: `MIRTYPE_NONE`, `WEATHER_LAST`, settings
levels commented), #1607 (Wanted, zones, cutscenecamera), #1601 (Stats.cpp's clamps and `CheckForThreshold`), #1602
(Ropes) and part of #1593 (Entity): `Camera.h`'s `IsSphereVisible` uses the DWARF's `vecCentre`, the inverse-matrix
accessors and the DWARF's nested `CCamera::FRUSTUM_*` enum.

**Learned**

- A merged store keeps one statement's line, and that tells the statement order even when the bytes don't care.
  `CTheZones::InitZonesPopulationSettings`' bit fields are written as one read-modify-write: the load carries the
  first bit-field statement's line and the store the last one's (`bNoCops`). The zeroed gang strengths and
  `DealerStrength` share the gang loop's line only when `DealerStrength = 0` comes just before the loop. Other orders
  compile to the same bytes but put the lines elsewhere (`tools/lines.py --obj`).
- A local whose location list is only `const 0` (`DW_AT_const_value`) never takes another value, so the code returns
  early instead of setting it: `CStats::CheckForThreshold`'s `valid_new_value` is `false`, and the `true` result is
  an early `return true`. A version that sets it to `true` and returns it at the end compiles the same but gives
  `=0 =1`.
- `CMaths::Max`/`Min` operand order shows in the inlined copies' location lists (`--inlined`: `v1` is the constant).
  Swapping the operands doesn't change the bytes.
- Adding the DWARF's `FRUSTUM_*` to `Camera.h` and using it in the inline `IsSphereVisible` fixed the enum list of 21
  units at once (`tools/cuenums.py --brief` over every object, before and after; none got worse). An enum used in a
  widely inlined header body is worth a whole-tree check like that.

**Next**

- #1593 (Entity): `CPtrListDoubleLink::Remove`/`CPtrListSingleLink::Remove`'s `pOldNode` (in a block with no code of
  its own: `PtrList.h`, shared) and `CGlass::GlassObjectKeepsOwnModel`'s `pModel`; `NULL_MEM_ID` can't be placed (no
  memory-id calls are left in the Android objects).
